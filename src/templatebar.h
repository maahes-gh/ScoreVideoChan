#pragma once
#include "tilelist.h"

// Chooses the settings of a template. The button shows which one the settings began with,
// and a menu beside it holds everything else: keeping the present settings as a new
// template, deleting templates, writing and reading files for others, and going back. A
// right click on the button makes the template the default for new scores.
class TemplateBar : public QWidget {
  public:
    explicit TemplateBar(Templates::Kind);
    std::function<Edit()> settings; // those on the screen
    std::function<void(const Edit &, const Templates::Look &)> chosen;
    std::function<void(const QString &key)> kept; // the present settings are a template now
    std::function<void()> reset;
    void refresh(bool usual); // after a change; tells whether everything is as at first
    void open();              // the list
    void addButton(QPushButton *more) { line->addWidget(more); }
    struct Name {
        QString text;
        bool changed; // since the template was chosen
        bool found;   // there is such a template
    };
    Name nameOf(const Edit &) const;
    const Templates::Look *find(const QString &key) const;
    void setResetTip(const QString &tip) { resetAction->setToolTip(tip); }
    void tell(const QString &);        // below the list, until the settings change
    void receive(const QString &file); // from someone else
    // The template that the settings began with. Nothing for the usual ones, whose values
    // every setting offers anyway.
    std::optional<Templates::Look> origin() const;
    // The way back to the value that a setting has in this template. "copy" takes it from
    // the second one to the first, and "words" tells it.
    using Copy = std::function<void(Edit &, Edit &)>;
    std::optional<Back> back(const Copy &, const std::function<QString(Edit &)> &words,
                             const std::function<void(const Edit &)> &apply) const;

  protected:
    void changeEvent(QEvent *) override;

  private:
    QAction *addAction(const QString &shape, const QString &text, std::function<void()>,
                       const QString &tip = {});
    void colourIcons();
    void read();
    void choose(const QString &key);
    void offerDefault(const QString &key, QPoint);
    void save();
    void remove();
    void share();
    // The template with the same settings, and the one that these began with
    std::pair<const Templates::Look *, const Templates::Look *> origins(const Edit &) const;
    const Templates::Kind kind;
    const QList<Templates::Look> presets;
    QList<Templates::Look> own;
    QString now; // the key of the one in use, if the settings are the same
    QString name;
    Edit told; // the settings when the note was written
    QLabel *note = new QLabel;
    QPushButton *button, *moreButton;
    QHBoxLayout *line = new QHBoxLayout; // of the buttons
    QMenu *menu = new QMenu(this);
    QHash<QAction *, QString> shapes;
    QAction *saveAction, *shareAction, *receiveAction, *removeAction, *backAction, *resetAction;
    TileList *list;
};
