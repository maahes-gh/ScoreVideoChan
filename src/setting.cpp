#include "setting.h"
#include "tempo.h"

static double floorOf(const Piano &piano, const Room &room) {
    return room.high - (piano.on ? piano.rows() : 0);
}

bool Setting::prepare(const Assets &data, QSize size, const Edit &wanted, double begins, const Room &r) {
    const bool same = bare && bare->image.size() == size && edit.backdrop == wanted.backdrop;
    const auto played = wanted.piano.midi.isEmpty() ? data.notes : data.midis[wanted.piano.midi];
    if (same && edit.piano == wanted.piano && edit.visual == wanted.visual && top == begins &&
        room == r && source.isSharedWith(played))
        return false;
    if (!same)
        bare = std::make_unique<Ground>(groundOf(wanted.backdrop, size));
    edit = wanted;
    top = begins;
    room = r;
    source = played;
    notes = notesOf(data, edit.piano);
    ground = std::make_unique<Ground>(*bare);
    keyboard.reset();
    visual.reset();
    breath.reset();
    // Both follow the key, so they begin with the same colour.
    if (edit.piano.keys && edit.backdrop.keys && greyness(ground->mean) > .5)
        ground->accent = colourOf(Tint{.82, .1, hueOfGrey});
    if (edit.piano.on)
        keyboard = std::make_unique<Keyboard>(edit.piano, notes, *ground, room);
    if (edit.visual.on())
        visual = std::make_unique<Visualizer>(edit.visual, edit.piano, notes, data.music, *ground,
                                              int(top), int(floorOf(edit.piano, room)), room);
    rest = ground->image;
    mood = {};
    return true;
}

bool Setting::follow(const Music &music, int ms) {
    const auto &drop = edit.backdrop;
    if (drop.sounds && !breath)
        breath = std::make_unique<Breath>(notes);
    const double sound = drop.sounds ? breath->at(ms - edit.piano.shift) : 0;
    const auto now = drop.moving() ? moodOf(music, drop, ground->tone.dark, ms, sound) : Mood{};
    if (now == mood)
        return false;
    mood = now;
    ground->image = rest;
    ::follow(ground->image, ground->mean, now,
             qRound(floorOf(edit.piano, room) * ground->image.height() / room.high));
    return true;
}

// At least three octaves, from a C or an F to an E or a B, where there are two white keys side by
// side. A piece with few notes would get keys like planks otherwise.
Room roomFor(const QList<Note> &notes, int from, int to, QSizeF size) {
    constexpr int fewest = 36;
    Room room{size.width(), size.height()};
    int low = Note::highest, high = Note::lowest;
    for (const auto &note : notes)
        if (note.ms < to && note.end > from) {
            low = qMin(low, note.key);
            high = qMax(high, note.key);
        }
    if (low > high) // nothing sounds
        return room;
    const int lacks = qMax(0, fewest - (high - low + 1));
    low -= lacks / 2;
    high += lacks - lacks / 2;
    // What is beyond one end goes to the other.
    const int under = qMax(0, Note::lowest - low), over = qMax(0, high - Note::highest);
    low = qMax(Note::lowest, low + under - over);
    high = qMin(Note::highest, high + under - over);
    while (low > Note::lowest && low % 12 != 0 && low % 12 != 5)
        --low;
    while (high < Note::highest && high % 12 != 4 && high % 12 != 11)
        ++high;
    room.lowest = low;
    room.highest = high;
    return room;
}

// The keys keep their shape, so they are as much higher as they are wider. A note has a longer way.
Edit standing(Edit edit, const Room &room) {
    constexpr double most = .2; // of the height of the picture
    edit.piano.on = true;
    const double rows = qMin(edit.piano.rows() * room.white() / Room{}.white(), room.high * most);
    edit.piano.height = qRound(rows * 100 / 1080);
    if (!edit.visual.on())
        edit.visual.kind = Visual::usual;
    constexpr int slowest = 8000;
    edit.visual.lead = qMax(edit.visual.lead, qMin(slowest, edit.visual.lead * 7 / 5));
    return edit;
}
