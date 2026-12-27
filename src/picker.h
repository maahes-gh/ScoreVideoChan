#pragma once
#include "widgets.h"

struct Swatch {
    QString key, name; // the key is the path of an image, or anything else for fixed ones
    QImage picture;
};

// Chooses a transition from a list or a background from small pictures. Has
// buttons to add and delete own images.
class Picker : public QWidget {
  public:
    explicit Picker(Gallery::Kind, const QList<Swatch> &fixed = {});
    std::function<void(const QString &key)> picked;
    std::function<void(const QString &file)> removed; // the image was deleted
    void select(const QString &key);                  // also shows an image from elsewhere
    void add();
    QHBoxLayout *row = new QHBoxLayout; // of the buttons, has room for more

  private:
    void fill();
    void remove();
    const Gallery::Kind kind;
    const QList<Swatch> fixed;
    QStringList files; // shown after the fixed ones
    QString current;
    ComboBox *list = nullptr;    // of transitions, by name
    QGridLayout *grid = nullptr; // of backgrounds
    QHash<QString, QToolButton *> buttons;
    bool filled = false;
    QPushButton *removeButton = new QPushButton;
};
