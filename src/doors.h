#pragma once
#include "ease.h"
#include <QPixmap>

// How windows, menus and lists open. A window appears in its place and only its parts move,
// because one that flies there from its button makes the eyes tired.

// Follows all windows of the program from now on.
void watchDoors();
// How far the list of a button or a box is open, for its arrow: 0 to 1.
double openness(const QWidget *);
// The parts of a window come in one after the other, from the top down. Those with the
// property "lively" have a way of their own.
void enterParts(QWidget *window, QPoint from, int between, int wait = 0);
// Does something that changes the look of all windows. The new one spreads from the place
// that was pressed.
void spread(const std::function<void()> &change);
// A picture grows or shrinks from one place of the window to another. Both are on the desktop.
void fly(QWidget *window, const QPixmap &, QRect from, QRect to);
// Says no: the widget moves to both sides and comes to rest.
void shiver(QWidget *);
