#include "hues.h"
#include "thumbnail.h"

static Hues made(bool dark) {
    const auto colour = [dark](double light, double some, double darkLight, double darkSome, double hue) {
        return colourOf(dark ? Tint{darkLight, darkSome, hue} : Tint{light, some, hue});
    };
    constexpr double gold = Hues::lead, sky = Hues::sky, wisteria = Hues::wisteria;
    Hues s;
    s.base = colour(1, 0, .155, .007, wisteria);
    s.surface = colour(1, 0, .225, .011, wisteria);
    s.ink = colour(.2, .004, .96, .006, gold);
    s.second = colour(.445, .013, .78, .008, wisteria);
    s.muted = colour(.515, .013, .67, .013, wisteria);
    s.gold = colour(.8, .11, .79, .088, gold);
    s.onGold = colourOf({.19, .015, gold});
    s.sign = colour(.52, .09, .82, .075, gold);
    s.chosen = colour(.905, .03, .35, .042, sky);
    s.silence = colour(.855, .05, .41, .075, wisteria);
    s.upperLeft = colour(.93, .024, .25, .036, sky);
    s.upperRight = colour(.945, .02, .22, .034, wisteria);
    s.lowerLeft = colour(.955, .014, .195, .03, wisteria);
    s.lowerRight = colour(.948, .042, .255, .03, gold);
    return s;
}

const Hues &Hues::of(bool dark) {
    static const Hues light = made(false), night = made(true);
    return dark ? night : light;
}
