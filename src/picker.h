#pragma once
#include "tilelist.h"

// Chooses a transition or a background from a list of pictures that opens below a button.
// Has more buttons to add and delete own images.
class Picker : public QWidget {
  public:
    // The fixed ones come before the images. One that cannot be drawn is not offered now.
    // The title tells what it is for, if that is not the kind.
    Picker(Gallery::Kind, const QList<Choice> &fixed, const QString &title = {});
    std::function<void(const QString &key)> picked;
    std::function<void(const QString &file)> removed; // the image was deleted
    void select(const QString &key);                  // also shows an image from elsewhere
    void setFixed(const QList<Choice> &);
    void add();
    void offer(const Usual &);          // on a right click
    QHBoxLayout *row = new QHBoxLayout; // of the buttons, has room for more

  private:
    void open();
    void remove();
    void showNow();
    Choice choiceOf(const QString &file) const;
    const Gallery::Kind kind;
    const QString title;
    QList<Choice> fixed;
    QString current;
    QByteArray shown; // the picture on the button
    QPushButton *button = new QPushButton;
    TileList *list = nullptr;
    QPushButton *removeButton = new QPushButton;
};
