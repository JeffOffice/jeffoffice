#pragma once
// What is shown from a file is shown as the text it is: a note, a link's address or tip, a sheet's or a name's text, and a file's name are never read as markup (a label or a message box
// reads markup unless told not to, and markup can name a picture to fetch). These are the ways to show such text.

#include "app/uistyle.h"

#include <QLabel>
#include <QMessageBox>
#include <QList>
#include <QString>
#include <QStringList>
#include <QTextBrowser>
#include <QUrl>
#include <QTextDocument>

namespace jp {

// A tooltip (and anything else that is given a text that may be taken for markup) that shows `text` as it is, line breaks and all. A text that Qt would not take for
// markup is returned as it is, so that code reading the tooltip back (for a name to speak, say) still gets the text.
inline QString plainToolTip(const QString &text)
{
    if (!Qt::mightBeRichText(text)) return text;
    return QStringLiteral("<p style='white-space:pre-wrap'>") + text.toHtmlEscaped() + QStringLiteral("</p>");
}

// A command's text as a person reads it: the "&" that marks a shortcut letter is taken out ("&Open" is "Open"), "&&" is one "&", and an "&" that cannot mark a letter (before a space or at the end,
// as in "Header & Footer") is the sign itself and stays. (Qt's own reading takes out every single "&", and "Header & Footer" is spoken and drawn as "Header  Footer".)
inline QString withoutMnemonic(const QString &text)
{
    QString out;
    out.reserve(text.size());
    for (qsizetype i = 0; i < text.size(); ++i) {
        if (text[i] != QLatin1Char('&')) {
            out += text[i];
            continue;
        }
        const bool last = i + 1 >= text.size();
        if (!last && text[i + 1] == QLatin1Char('&')) {
            out += QLatin1Char('&');
            ++i;
        } else if (last || text[i + 1].isSpace()) {
            out += QLatin1Char('&');
        }
    }
    return out;
}

// A command's text as the action holds it, so that a menu draws and names it as it reads: Qt takes out every single "&" of an action's text, so an "&" that is the sign itself ("Reset Picture & Size", an
// "&" before a space or at the end) is written "&&" (Qt draws that as one "&"). A shortcut mark ("&File") and an "&&" already there are kept. Every reader of the text takes it back out with
// withoutMnemonic (which reads "&&" as "&") or, to find the text a translation was made from, with fromMenuText.
inline QString menuText(const QString &text)
{
    QString out;
    out.reserve(text.size() + 2);
    for (qsizetype i = 0; i < text.size(); ++i) {
        out += text[i];
        if (text[i] != QLatin1Char('&')) continue;
        if (i + 1 < text.size() && text[i + 1] == QLatin1Char('&')) {
            out += text[++i];
        } else if (i + 1 >= text.size() || text[i + 1].isSpace()) {
            out += QLatin1Char('&');
        }
    }
    return out;
}

// The text as it was before menuText, for a lookup of what a translation was made from (each "&&" is one "&"; the same where it was typed that way).
inline QString fromMenuText(const QString &text)
{
    QString out = text;
    return out.replace(QLatin1String("&&"), QLatin1String("&"));
}

// What a screen reader says for a box that a label stands for: the label's text without the shortcut mark and the colon, so that a box that is named from a label already shown in
// the dialog adds no new string.
inline QString fieldName(QString label)
{
    label = withoutMnemonic(label);
    label = label.trimmed();
    while (label.endsWith(QLatin1Char(':')) || label.endsWith(QChar(0xFF1A))) label.chop(1);
    return label.trimmed();
}

// A label that shows its text as it is.
inline QLabel *plainLabel(QLabel *label)
{
    label->setTextFormat(Qt::PlainText);
    return label;
}

// A message box that shows its text (and its extra text) as it is; the button the person chose.
inline int plainBox(QWidget *parent, QMessageBox::Icon icon, const QString &title, const QString &text, QMessageBox::StandardButtons buttons = QMessageBox::Ok,
                    QMessageBox::StandardButton preferred = QMessageBox::NoButton)
{
    jp::MessageBox box(icon, title, text, buttons, parent);
    box.setTextFormat(Qt::PlainText);
    if (preferred != QMessageBox::NoButton) box.setDefaultButton(preferred);
    return box.exec();
}

// A message of statistics: each section is a bold heading and then one line per statistic. The headings and lines are escaped, so the message is rich text
// made only of what this builds (nothing typed into a file is ever put in).
struct StatsSection {
    QString heading;
    QStringList lines;
};
inline QString statsRichText(const QList<StatsSection> &sections)
{
    QString html;
    for (const StatsSection &s : sections) {
        if (!s.heading.isEmpty())
            html += QStringLiteral("<p style='margin-top:%1;margin-bottom:0'><b>").arg(html.isEmpty() ? 0 : 10) + s.heading.toHtmlEscaped() + QStringLiteral("</b></p>");
        for (const QString &line : s.lines) html += QStringLiteral("<p style='margin-top:0;margin-bottom:0'>") + line.toHtmlEscaped() + QStringLiteral("</p>");
    }
    return html;
}
inline void statsInformation(QWidget *parent, const QString &title, const QList<StatsSection> &sections)
{
    // (The box's first part is the heading it shows in its lead style and the rest is its detail: the first section's heading is the first part.)
    QList<StatsSection> rest = sections;
    const QString lead = rest.isEmpty() ? QString() : rest.first().heading;
    if (!rest.isEmpty()) rest.first().heading.clear();
    jp::MessageBox box(QMessageBox::Information, title, lead.toHtmlEscaped(), QMessageBox::Ok, parent);
    box.setTextFormat(Qt::RichText);
    box.setInformativeText(statsRichText(rest));
    box.exec();
}

// The same for the static message boxes (QMessageBox::information and its kin read markup unless told not to).
inline QMessageBox::StandardButton plainInformation(QWidget *parent, const QString &title, const QString &text, QMessageBox::StandardButtons buttons = QMessageBox::Ok,
                                                    QMessageBox::StandardButton preferred = QMessageBox::NoButton)
{
    return QMessageBox::StandardButton(plainBox(parent, QMessageBox::Information, title, text, buttons, preferred));
}
inline QMessageBox::StandardButton plainWarning(QWidget *parent, const QString &title, const QString &text, QMessageBox::StandardButtons buttons = QMessageBox::Ok,
                                                QMessageBox::StandardButton preferred = QMessageBox::NoButton)
{
    return QMessageBox::StandardButton(plainBox(parent, QMessageBox::Warning, title, text, buttons, preferred));
}
inline QMessageBox::StandardButton plainQuestion(QWidget *parent, const QString &title, const QString &text, QMessageBox::StandardButtons buttons = QMessageBox::Yes | QMessageBox::No,
                                                 QMessageBox::StandardButton preferred = QMessageBox::NoButton)
{
    return QMessageBox::StandardButton(plainBox(parent, QMessageBox::Question, title, text, buttons, preferred));
}

// A text browser that never loads a picture or any other file the text it shows names (Markdown from the internet can name a picture on another computer).
class NoResourceBrowser : public QTextBrowser {
public:
    using QTextBrowser::QTextBrowser;
    QVariant loadResource(int, const QUrl &) override { return QVariant(); }
};

} // namespace jp
