#include "player.h"
#include <QAudioDevice>
#include <QMediaDevices>
#include <QThreadPool>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <combaseapi.h>
#include <windows.h>

Player::Player(const Plan &p) : plan(p) {
    timer.setInterval(16);
    connect(&timer, &QTimer::timeout, this, &Player::tick);
    connect(&media, &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error, QString error) {
        pause();
        failed(say("音声を再生できません。\n", "The audio could not be played.\n") + error);
    });
}

void Player::prepare() {
    // It only has to play WAV files, for which that of Windows is more exact than the FFmpeg of
    // Qt, and 18 MB smaller.
    if (!qEnvironmentVariableIsSet("QT_MEDIA_BACKEND"))
        qputenv("QT_MEDIA_BACKEND", "windows");
    QThreadPool::globalInstance()->start([] {
        // What Qt finds is kept and used by the other threads too, so it must not belong
        // to this one, which ends.
        CO_MTA_USAGE_COOKIE kept;
        CoIncrementMTAUsage(&kept);
        CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        QMediaDevices::defaultAudioOutput();
        CoUninitialize();
    });
}

void Player::load(Data d) {
    data = d;
    const auto &replaced = plan.edit.audioPath;
    const auto sound = !d ? QString() : replaced.isEmpty() ? d->audio : d->sounds.value(replaced);
    if (sound == file)
        return;
    file = sound;
    if (!file.isEmpty() && !audio) {
        audio = std::make_unique<QAudioOutput>();
        media.setAudioOutput(audio.get());
        setVolume(volume);
    }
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
    moved = true;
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
    } else if ((moved || !sounding) && !loading()) {
        media.setPosition(want);
        media.play();
        sounding = true;
        moved = arrived = false;
        sent.start();
    }
}

void Player::tick() {
    if (!on)
        return;
    // A position set while the file is still loading is ignored, so wait for it.
    if ((moved || !sounding) && plan.soundAt(pos) >= 0 && loading()) {
        startPos = pos;
        clock.restart();
        return;
    }
    int now = startPos + int(clock.elapsed());
    // What it tells right after an order can still be anything.
    if (sounding && media.isPlaying() && media.position() > 0 && sent.elapsed() > 250) {
        const int heard = plan.videoAt(int(media.position()));
        arrived |= heard > startPos - 120 && heard < now + 120; // maybe late, but on its way
        if (!arrived) {
            // Windows forgets a new place if it is still busy with another order. What is
            // heard then is the old one, which the picture must not follow.
            media.setPosition(qMax(0, plan.soundAt(now)));
            sent.start();
        } else if (qAbs(heard - now) > 120) {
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
    const auto &look = edit.look(plan.act(pos));
    ran((!edit.keys.empty() && poseAt(plan, pos) != poseAt(plan, before)) || look.piano.on ||
        look.flow.waits() || look.visual.on() || edit.info.on() || look.backdrop.moving() ||
        plan.change(before) || plan.change(pos) || (pos < plan.intro && edit.opening.moves()) ||
        pos >= plan.musicEnd());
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
    if (!on || scrubbing)
        silence();
    pos = qBound(plan.from, ms, plan.to - 1);
    jumped();
    if (on && !scrubbing)
        run();
}

void Player::playFrom(int ms) {
    seek(ms);
    if (!on)
        toggle();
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
    volume = percent;
    // Loudness is not proportional to the amplitude.
    if (audio)
        audio->setVolume(QAudio::convertVolume(float(percent / 100.), QAudio::LogarithmicVolumeScale,
                                               QAudio::LinearVolumeScale));
}

// In percent, the same in every window. It is read only once, since the bars are refreshed
// after each change of the video.
static int &commonVolume() {
    static int percent = QSettings().value("volume", 100).toInt();
    return percent;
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
    connect(play, &QPushButton::clicked, this, [this] { player.toggle(); });
    row->addWidget(play);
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
        QSettings().setValue("volume", commonVolume() = percent);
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
    play->setPlaying(on);
    volume->setValue(commonVolume());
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
