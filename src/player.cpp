#include "player.h"

Player::Player(const Plan &p) : plan(p) {
    media.setAudioOutput(&audio);
    timer.setInterval(16);
    connect(&timer, &QTimer::timeout, this, &Player::tick);
    connect(&media, &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error, QString error) {
        pause();
        failed(say("音声を再生できません。\n", "The audio could not be played.\n") + error);
    });
}

void Player::load(Data d) {
    data = d;
    const auto &replaced = plan.edit.audioPath;
    const auto sound = !d ? QString() : replaced.isEmpty() ? d->audio : d->sounds.value(replaced);
    if (sound == file)
        return;
    file = sound;
    media.setSource(file.isEmpty() ? QUrl() : QUrl::fromLocalFile(file));
}

void Player::silence() {
    timer.stop();
    media.pause();
    sounding = false;
}

void Player::pause() {
    on = false;
    silence();
    switched();
}

// Continues from pos. Used by play, and after seeking while playing.
void Player::run() {
    startPos = pos;
    sounding = false;
    clock.restart();
    syncSound();
    timer.start();
}

void Player::syncSound() {
    const int want = plan.soundAt(pos);
    if (want < 0) {
        if (sounding)
            media.pause();
        sounding = false;
    } else if (!sounding && !loading()) {
        media.setPosition(want);
        media.play();
        sounding = true;
    }
}

void Player::tick() {
    if (!on)
        return;
    // A position set while the file is still loading is ignored, so wait for it.
    if (!sounding && plan.soundAt(pos) >= 0 && loading()) {
        startPos = pos;
        clock.restart();
        return;
    }
    int now = startPos + int(clock.elapsed());
    if (sounding && media.isPlaying() && media.position() > 0) {
        const int heard = plan.videoAt(int(media.position()));
        if (qAbs(heard - now) > 120) {
            startPos = now = heard;
            clock.restart();
        }
    }
    if (now >= plan.to) {
        pause();
        pos = plan.to - 1;
        jumped();
        return;
    }
    const int before = pos;
    pos = qMax(plan.from, now);
    syncSound();
    if (plan.index(before) != plan.index(pos)) {
        jumped();
        return;
    }
    const auto &edit = plan.edit;
    ran((!edit.keys.empty() && poseAt(plan, pos) != poseAt(plan, before)) || edit.piano.on ||
        edit.flow.on || edit.backdrop.moving() || plan.change(before) || plan.change(pos) ||
        (pos < plan.intro && edit.opening.moves()) || pos >= plan.musicEnd());
}

void Player::toggle() {
    if (!data)
        return;
    if (on) {
        pause();
        return;
    }
    if (pos >= plan.to - 1)
        seek(plan.from);
    on = true;
    switched();
    run();
}

void Player::seek(int ms) {
    if (!data)
        return;
    silence();
    pos = qBound(plan.from, ms, plan.to - 1);
    jumped();
    if (on && !scrubbing)
        run();
}

void Player::scrub(bool begin) {
    scrubbing = begin;
    if (begin)
        silence();
    else if (on)
        run();
}

void Player::step(int direction) {
    if (!data)
        return;
    const int target = plan.adjacent(pos, direction);
    if (target != pos)
        seek(target);
}

void Player::stepMeasure(int direction) {
    if (!data)
        return;
    const auto &beats = data->beats;
    const int now = pos - plan.intro;
    if (direction > 0) {
        const auto next = std::upper_bound(beats.begin(), beats.end(), now);
        if (next != beats.end())
            seek(plan.intro + *next);
        else if (plan.outro > 0 && plan.inMusic(pos))
            seek(plan.musicEnd());
    } else {
        const auto next = std::lower_bound(beats.begin(), beats.end(), now);
        seek(next == beats.begin() ? 0 : plan.intro + *std::prev(next));
    }
}

void Player::stepFrame(int direction) {
    const int fps = plan.edit.fps;
    seek(qRound((qRound(pos * double(fps) / 1000.) + direction) * 1000. / fps));
}

bool Player::press(const QKeyEvent &e) {
    const auto modifiers = e.modifiers() & ~Qt::KeypadModifier;
    if (e.key() == Qt::Key_Space && !modifiers) {
        if (!e.isAutoRepeat())
            toggle();
        return true;
    }
    if (e.key() != Qt::Key_Left && e.key() != Qt::Key_Right)
        return false;
    const int direction = e.key() == Qt::Key_Right ? 1 : -1;
    if (!modifiers)
        step(direction);
    else if (modifiers == Qt::ShiftModifier)
        stepMeasure(direction);
    else if (modifiers == Qt::ControlModifier)
        stepFrame(direction);
    else
        return false;
    return true;
}

// The volume of this program only. The video always gets the full sound.
void Player::setVolume(int percent) {
    // Loudness is not proportional to the amplitude.
    audio.setVolume(QAudio::convertVolume(float(percent / 100.), QAudio::LogarithmicVolumeScale,
                                          QAudio::LinearVolumeScale));
}

PlayBar::PlayBar(Player &p) : player(p) {
    auto row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(8);
    const auto add = [&](const QString &shape, const QString &tip, auto action) {
        auto button = iconButton(shape, tip);
        connect(button, &QPushButton::clicked, this, action);
        row->addWidget(button);
        return button;
    };
    back = add("back", say("前の画面へ (←)", "Previous screen (←)"), [this] { player.step(-1); });
    play = add("play", {}, [this] { player.toggle(); });
    play->setObjectName("play");
    play->setIconSize(QSize(24, 24));
    play->setFixedSize(60, 40);
    next = add("next", say("次の画面へ (→)", "Next screen (→)"), [this] { player.step(1); });
    row->addSpacing(8);
    mute = add("sound", {}, [this] { volume->setValue(volume->value() ? 0 : loud); });
    volume->setRange(0, 100);
    volume->setPageStep(10);
    volume->setFixedWidth(84);
    volume->setAccessibleName(say("音量", "Volume"));
    connect(volume, &QSlider::valueChanged, this, [this](int percent) {
        QSettings().setValue("volume", percent);
        showVolume();
    });
    offerUsual(volume, {[] { return QString("100%"); }, [this] { return volume->value() == 100; },
                        [this] { volume->setValue(100); }});
    row->addWidget(volume);
    refresh();
}

void PlayBar::refresh() {
    const bool on = player.playing();
    setShape(back, "back");
    setShape(next, "next");
    setShape(play, on ? "pause" : "play");
    play->setToolTip(on ? say("停止 (スペース)", "Stop (Space)")
                        : say("再生 (スペース)", "Play (Space)"));
    play->setAccessibleName(on ? say("停止", "Stop") : say("再生", "Play"));
    volume->setValue(QSettings().value("volume", 100).toInt());
    showVolume();
}

void PlayBar::showVolume() {
    const int percent = volume->value();
    if (percent)
        loud = percent;
    player.setVolume(percent);
    setShape(mute, percent ? "sound" : "muted");
    const auto action = percent ? say("音を消す", "Mute") : say("音を出す", "Unmute");
    mute->setToolTip(action);
    mute->setAccessibleName(action);
    volume->setToolTip(say("再生の音量 %1%\n動画の音量は変わりません。",
                           "Playback volume %1%\nThe video is not affected.")
                           .arg(percent));
}
