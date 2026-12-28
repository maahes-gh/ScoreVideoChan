#pragma once
#include "templatelist.h"

// Chooses the settings of a template, keeps the present ones as a new template,
// deletes templates, or goes back to the usual settings. The button shows which
// template is in use. A right click makes one the default for new scores.
class TemplateBar : public QWidget {
  public:
    explicit TemplateBar(Templates::Kind);
    std::function<Edit()> settings; // those on the screen
    std::function<void(const Edit &, const Templates::Look &)> chosen;
    std::function<void()> reset;
    void refresh(bool usual); // after a change; tells whether everything is as at first
    void setResetTip(const QString &tip) { resetButton->setToolTip(tip); }
    void tell(const QString &); // below the list, until the settings change

  private:
    void read();
    void open();
    void choose(const QString &key);
    void offerDefault(const QString &key, QPoint);
    void save();
    void remove();
    const Templates::Kind kind;
    const QList<Templates::Look> presets;
    QList<Templates::Look> own;
    QString last; // the key of the one that was chosen or saved last
    QString now;  // the key of the one in use, if there is one
    Edit told;    // the settings when the note was written
    QLabel *note = new QLabel;
    QPushButton *button, *saveButton = new QPushButton, *removeButton = new QPushButton,
                         *resetButton = new QPushButton;
    TemplateList *list;
};
