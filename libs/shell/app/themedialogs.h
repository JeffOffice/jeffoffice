#pragma once
// The boxes and menus of themes that every app with themes shares (JeffDeck and JeffWrite): Create New Theme Colors (the twelve colors, a preview, and a name), Create New Theme Fonts
// (a heading and a body font, a preview, and a name), and the menus of the Colors and Fonts galleries (the sets a person made, the built-in ones, Create New, and Reset). The sets are
// those of libs/office/office/themelib.h; the apps apply a choice to their own documents.

#include "core/export.h"
#include "office/themelib.h"

#include <QDialog>
#include <QIcon>
#include <QListWidget>
#include <QMenu>
#include <QWidget>
#include <functional>

class QComboBox;
class QLineEdit;
class QPushButton;

namespace jp {

// The twelve colors as a row of swatches, over a line of sample text in the theme's two fonts.
class JO_COMMON_EXPORT ThemePreview : public QWidget {
    Q_OBJECT
public:
    explicit ThemePreview(QWidget *parent = nullptr);
    void setColors(const office::ThemeColors &colors);
    void setFonts(const QString &heading, const QString &body);
    const office::ThemeColors &colors() const { return m_colors; }
    QSize sizeHint() const override { return QSize(420, 96); }
    QSize minimumSizeHint() const override { return QSize(300, 80); }

protected:
    void paintEvent(QPaintEvent *) override;

private:
    office::ThemeColors m_colors;
    QString m_heading, m_body;
};

// Create New Theme Colors. It starts from `start`; the name is "Custom 1" and on unless the start is a custom set already. Accepting keeps the set in the user's folder (every app shows it).
class JO_COMMON_EXPORT ThemeColorsDialog : public QDialog {
    Q_OBJECT
public:
    explicit ThemeColorsDialog(const office::ThemeColors &start, QWidget *parent = nullptr);
    office::ThemeColors result() const;
    // Names a set of one's own may not have, besides those of every built-in set (the app's own built-in sets).
    void setReservedNames(const QStringList &names) { m_reserved = names; }
    // For tests and the buttons: a slot's color, and the name.
    void setSlot(int slot, const QColor &color);
    QPushButton *slotButton(int slot) const { return m_buttons[slot]; }
    QLineEdit *nameEdit() const { return m_name; }
    ThemePreview *preview() const { return m_preview; }
    void accept() override;

private:
    void paintButton(int slot);
    office::ThemeColors m_colors;
    QStringList m_reserved;
    QPushButton *m_buttons[office::Theme::ColorCount] = {};
    QLineEdit *m_name;
    ThemePreview *m_preview;
};

// Create New Theme Fonts.
class JO_COMMON_EXPORT ThemeFontsDialog : public QDialog {
    Q_OBJECT
public:
    explicit ThemeFontsDialog(const office::ThemeFonts &start, QWidget *parent = nullptr);
    office::ThemeFonts result() const;
    void setReservedNames(const QStringList &names) { m_reserved = names; }
    QComboBox *headingBox() const { return m_heading; }
    QComboBox *bodyBox() const { return m_body; }
    QLineEdit *nameEdit() const { return m_name; }
    ThemePreview *preview() const { return m_preview; }
    void accept() override;

private:
    void updatePreview();
    QStringList m_reserved;
    QComboBox *m_heading, *m_body;
    QLineEdit *m_name;
    ThemePreview *m_preview;
};

// Whether a name (any case) is in the list.
bool themeNameTaken(const QStringList &names, const QString &name);
// Tells the person, once, what the sets folder did (a file it could not read was kept aside): to call after a save.
void showThemeStoreNotices(QWidget *parent);
// A name for a new set that no custom or built-in set has: "Custom 1", "Custom 2"...
QString newThemeSetName(const QStringList &taken);
// Four swatches in two rows of the set's colors, as a menu shows a scheme.
QIcon themeColorsIcon(const office::ThemeColors &colors);

// A set of effect styles as three small shapes in a row, each drawn as its style gives (the subtle, the moderate, and the intense look: shadows and glows); `current` puts a check mark in its corner.
QIcon themeEffectsIcon(const office::ThemeEffects &effects, bool current = false);

// The Effects gallery: each set as its sample over its name, the current one marked (selected, with a check mark, and "Current" for a screen reader). Arrow keys move, Enter and Space choose.
class JO_COMMON_EXPORT ThemeEffectsGallery : public QListWidget {
    Q_OBJECT
public:
    explicit ThemeEffectsGallery(QWidget *parent = nullptr);
    // The sets in the order shown; the one equal to `current` is marked.
    void setSets(const QVector<office::ThemeEffects> &sets, const office::ThemeEffects &current);
    QSize sizeHint() const override;
    int currentSet() const { return m_current; }   // the marked one, -1 for none

Q_SIGNALS:
    void chosen(const office::ThemeEffects &effects);

protected:
    void keyPressEvent(QKeyEvent *e) override;

private:
    QVector<office::ThemeEffects> m_sets;
    int m_current = -1;
};

// What a menu of sets does when a choice is made.
struct ThemeMenuHooks {
    std::function<void(const office::ThemeColors &)> chooseColors;
    std::function<void(const office::ThemeFonts &)> chooseFonts;
    std::function<void(const office::ThemeEffects &)> chooseEffects;
    std::function<void()> reset;   // empty: no Reset entry
    // The names of the app's own built-in sets: a set of one's own may not have one.
    QStringList reservedNames;
    // Where the new box is shown over.
    QWidget *dialogParent = nullptr;
};

// The entries of the Theme Colors gallery's menu, after what the app puts first: the sets made by the person, `builtins`, Create New Theme Colors, and Reset. `current` is the colors the
// document has now (the set that has them is checked).
void addThemeColorsEntries(QMenu *menu, const QVector<office::ThemeColors> &builtins, const office::ThemeColors &current, const ThemeMenuHooks &hooks);
void addThemeFontsEntries(QMenu *menu, const QVector<office::ThemeFonts> &builtins, const office::ThemeFonts &current, const ThemeMenuHooks &hooks);

// The Effects gallery's menu: the file's own effect styles first (when no built-in set has them: `own`, empty for none), then `builtins` as a gallery of samples, and Reset. `current` is the
// document's now.
void addThemeEffectsEntries(QMenu *menu, const QVector<office::ThemeEffects> &builtins, const office::ThemeEffects &current, const office::ThemeEffects &own, const ThemeMenuHooks &hooks);

} // namespace jp
