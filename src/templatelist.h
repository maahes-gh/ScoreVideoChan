#pragma once
#include "widgets.h"

// Opens below a button and shows a small picture of every template under the
// headings of their groups.
class TemplateList : public QFrame {
  public:
    TemplateList(Templates::Kind, QWidget *parent);
    ~TemplateList() override;
    std::function<void(const QString &key)> picked;
    std::function<void(const QString &key, QPoint)> asked; // a right click, with its place
    void fill(const QList<Templates::Look> &);
    void mark(const QString &now, const QString &usual); // the one in use and the default
    void open(const QWidget *button);

  private:
    class Tile;
    void draw(Tile *);
    void describe(const Tile *); // null for none
    void step(const Tile *, int key);
    const Templates::Kind kind;
    QList<Tile *> tiles;
    QSet<QByteArray> drawing; // have been asked for
    QWidget *inside = nullptr;
    QScrollArea *scroll = new QScrollArea;
    QLabel *about = new QLabel;
    QThreadPool pool;
};
