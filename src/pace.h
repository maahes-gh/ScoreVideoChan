#pragma once
#include <QtGlobal>

// How things get from one place to another. All of these take the part of the time that has
// passed and return the part of the way, both from 0 to 1.
namespace Pace {
double arrive(double part);                      // shoots in and comes to rest slowly
double leave(double part);                       // starts slowly and is gone
double rush(double part);                        // holds back, rushes across and settles
double calm(double part);                        // the same without any haste
inline double even(double part) { return part; } // for parts with curves of their own
double spring(double part);                      // goes a little too far first
double swing(double part); // to one side, to the other and back to 0, weaker each time
// A soft body that lands: how wide and how high it is, 1 at the end.
struct Size {
    double wide, high;
};
Size jelly(double part);
} // namespace Pace
