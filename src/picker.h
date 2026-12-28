#pragma once
#include "widgets.h"

struct Swatch {
    QString key, name; // the key is the path of an image, or anything else for fixed ones
    QImage picture;    // null if it cannot be chosen now
    int group = 0;     // a line separates the groups in the list
};

// Chooses a transition or a background from a list with small pictures. Has
// buttons to add and delete own images.
class Picker : public QWidget {
  public:
    explicit Picker(Gallery::Kind, const QList<Swatch> &fixed = {});
    std::function<void(const QString &key)> picked;
    std::function<void(const QString &file)> removed; // the image was deleted
    void select(const QString &key);                  // also shows an image from elsewhere
    void setFixed(const QList<Swatch> &);
    void add();
    void offer(const Usual &);          // on a right click
    QHBoxLayout *row = new QHBoxLayout; // of the buttons, has room for more

  private:
    void fill();
    void remove();
    const Gallery::Kind kind;
    QList<Swatch> fixed;
    QStringList files; // shown after the fixed ones
    QString current;
    ComboBox *list = new ComboBox;
    bool filled = false;
    QPushButton *removeButton = new QPushButton;
};
