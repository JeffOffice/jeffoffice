#include "core/insertops.h"

#include "core/blockops.h"
#include "core/editops.h"
#include "core/fieldops.h"
#include "core/refops.h"
#include "core/tableops.h"
#include "core/writedoc.h"
#include "rtf/rtf.h"

#include <QCoreApplication>
#include <QDate>
#include <QLocale>
#include <QMimeData>
#include <QRegularExpression>
#include <QTextCursor>
#include <memory>

namespace jp::write {

void insertSymbol(WriteDoc &doc, QTextCursor &c, const QString &symbol, const QString &font)
{
    if (symbol.isEmpty()) return;
    const WriteDoc::StepGroup group(doc);
    insertText(doc, c, symbol);
    if (font.isEmpty()) return;
    // (The symbol just typed is the text before the caret.)
    QTextCursor made(c);
    made.setPosition(c.position() - int(symbol.size()));
    made.setPosition(c.position(), QTextCursor::KeepAnchor);
    setFontFamily(doc, made, font);
}

void insertBlankPage(WriteDoc &doc, QTextCursor &c)
{
    const WriteDoc::StepGroup group(doc);
    insertPageBreak(doc, c);
    insertPageBreak(doc, c);
}

namespace {
const QString kCoverMark = QStringLiteral("_JeffWriteCoverPage");

BookmarkSpan coverSpan(WriteDoc &doc)
{
    const StoryScan scan = scanStory(doc.story());
    const auto found = scan.bookmarkByName.constFind(kCoverMark.toLower());
    return found == scan.bookmarkByName.constEnd() ? BookmarkSpan() : scan.bookmarks[found.value()];
}
}

bool hasCoverPage(WriteDoc &doc)
{
    const BookmarkSpan s = coverSpan(doc);
    return s.start >= 0 && s.end > s.start;
}

bool removeCoverPage(WriteDoc &doc)
{
    const BookmarkSpan s = coverSpan(doc);
    if (s.start < 0 || s.end <= s.start) return false;
    const WriteDoc::StepGroup group(doc);
    QTextCursor c(doc.story());
    c.setPosition(s.start);
    // (To the start of the paragraph after the one the cover ends in: its paragraph mark goes with it.)
    const QTextBlock last = doc.story()->findBlock(s.end);
    c.setPosition(std::min(last.position() + last.length(), editableEnd(doc.story())), QTextCursor::KeepAnchor);
    removeSelection(doc, c);
    return true;
}

bool insertCoverPage(WriteDoc &doc, CoverDesign design, QString *problem)
{
    QTextDocument *story = doc.story();
    if (inTable(story->begin())) {
        if (problem) *problem = QCoreApplication::translate("jp::write::CoverPage", "A cover page can't go before a table at the very start of the document. Put a paragraph before the table first.");
        return false;
    }
    const WriteDoc::StepGroup group(doc);
    removeCoverPage(doc);
    struct Look {
        double size, before, after;
        bool bold;
        QColor color;
        Qt::Alignment align;
    };
    const QColor accent(0x1D, 0x55, 0xC4), gray(0x59, 0x59, 0x59), ink(0x20, 0x20, 0x20);
    Look looks[4];
    switch (design) {
    case CoverDesign::Classic:
        looks[0] = {36, 180, 12, true, accent, Qt::AlignHCenter};
        looks[1] = {18, 0, 160, false, gray, Qt::AlignHCenter};
        looks[2] = {14, 0, 4, false, ink, Qt::AlignHCenter};
        looks[3] = {12, 0, 0, false, gray, Qt::AlignHCenter};
        break;
    case CoverDesign::Band:
        looks[0] = {44, 200, 6, true, accent, Qt::AlignLeft};
        looks[1] = {20, 0, 200, false, gray, Qt::AlignLeft};
        looks[2] = {13, 0, 2, true, ink, Qt::AlignLeft};
        looks[3] = {12, 0, 0, false, gray, Qt::AlignLeft};
        break;
    case CoverDesign::Plain:
        looks[0] = {28, 72, 6, true, ink, Qt::AlignLeft};
        looks[1] = {14, 0, 72, false, gray, Qt::AlignLeft};
        looks[2] = {12, 0, 2, false, ink, Qt::AlignLeft};
        looks[3] = {11, 0, 0, false, gray, Qt::AlignLeft};
        break;
    }
    const QString lines[4] = {QCoreApplication::translate("jp::write::CoverPage", "Document Title"), QCoreApplication::translate("jp::write::CoverPage", "Subtitle"),
                              QCoreApplication::translate("jp::write::CoverPage", "Author Name"), QLocale().toString(QDate::currentDate(), QStringLiteral("MMMM d, yyyy"))};
    QTextCursor c(story);
    c.setPosition(0);
    // (The page break is the last character of the date's paragraph: what follows goes to the next page, with no empty paragraph before it.)
    insertText(doc, c, lines[0] + QLatin1Char('\n') + lines[1] + QLatin1Char('\n') + lines[2] + QLatin1Char('\n') + lines[3] + QString(flow::kPageBreak) + QLatin1Char('\n'));
    for (int i = 0; i < 4; ++i) {
        QTextCursor sel(story);
        sel.setPosition(story->findBlockByNumber(i).position());
        sel.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        setFontSize(doc, sel, looks[i].size);
        if (looks[i].bold) toggleBold(doc, sel);
        setTextColor(doc, sel, looks[i].color);
        setAlignment(doc, sel, looks[i].align);
        setSpacing(doc, sel, looks[i].before, looks[i].after);
    }
    QTextCursor all(story);
    all.setPosition(0);
    all.setPosition(story->findBlockByNumber(3).position() + story->findBlockByNumber(3).length() - 1, QTextCursor::KeepAnchor);
    return addBookmark(doc, all, kCoverMark, problem, true);
}

bool insertCoverPageBlock(WriteDoc &doc, const QByteArray &block, QString *problem)
{
    QTextDocument *story = doc.story();
    if (inTable(story->begin())) {
        if (problem) *problem = QCoreApplication::translate("jp::write::CoverPage", "A cover page can't go before a table at the very start of the document. Put a paragraph before the table first.");
        return false;
    }
    if (!blockCanBeInserted(block, problem)) return false;   // (before the cover there is goes: a block that can't be read leaves the document as it was)
    const WriteDoc::StepGroup group(doc);
    removeCoverPage(doc);
    QTextCursor c(story);
    c.setPosition(0);
    // (In paragraphs of its own at the start; a cover saved with the break that ends its page has it, and one saved without gets one, so that what follows goes to the next page.)
    if (!insertBlock(doc, c, block, BlockInsert::Paragraph, problem)) return false;
    if (story->characterAt(std::max(0, c.position() - 1)) != flow::kPageBreak) insertText(doc, c, QString(flow::kPageBreak));   // (as the built-in designs have it: the break ends the last paragraph, and no empty paragraph is made)
    QTextCursor all(story);
    all.setPosition(0);
    all.setPosition(std::max(1, story->findBlock(std::max(0, c.position() - 1)).position() + story->findBlock(std::max(0, c.position() - 1)).length() - 1), QTextCursor::KeepAnchor);
    return addBookmark(doc, all, kCoverMark, problem, true);
}

bool selectCoverPage(WriteDoc &doc, QTextCursor *selection)
{
    const BookmarkSpan s = coverSpan(doc);
    if (s.start < 0 || s.end <= s.start) return false;
    selection->setPosition(s.start);
    selection->setPosition(s.end, QTextCursor::KeepAnchor);
    return true;
}

bool insertTextFromFile(WriteDoc &doc, QTextCursor &c, const QByteArray &bytes, QString *problem)
{
    auto fail = [&](const QString &why) {
        if (problem) *problem = why;
        return false;
    };
    if (bytes.size() > kMostInsertedFile) return fail(QCoreApplication::translate("jp::write::InsertText", "That file is too large to put in a document."));
    if (c.document() != doc.story()) return fail(QCoreApplication::translate("jp::write::InsertText", "Text from a file goes in the text, not in a header, a footer, or a note."));
    QString err;
    std::unique_ptr<WriteDoc> other = WriteDoc::fromFile(bytes, &err);
    const WriteDoc::StepGroup group(doc);
    if (other) {
        QTextCursor all(other->story());
        all.setPosition(0);
        all.setPosition(editableEnd(other->story()), QTextCursor::KeepAnchor);
        if (other->story()->blockCount() > kMostInsertedParagraphs)
            return fail(QCoreApplication::translate("jp::write::InsertText", "That file has more than %1 paragraphs, which is more than can be put in at once.").arg(QLocale().toString(kMostInsertedParagraphs)));
        if (!all.hasSelection()) return fail(QCoreApplication::translate("jp::write::InsertText", "That file has no text."));
        const Clip clip = copySelection(*other, all);
        doc.pictureNotice.clear();
        if (!pasteClip(doc, c, clip)) return fail(doc.pictureNotice);   // (a chart or object the document has no room for: nothing from the file goes in, and it says why)
        return true;
    }
    // A plain text file: a paragraph for each line.
    if (bytes.contains('\0')) return fail(QCoreApplication::translate("jp::write::InsertText", "JeffWrite can't read that file as a document or as text."));
    QString text = QString::fromUtf8(bytes);
    text.replace(QStringLiteral("\r\n"), QStringLiteral("\n")).replace(QLatin1Char('\r'), QLatin1Char('\n'));
    if (text.endsWith(QLatin1Char('\n'))) text.chop(1);
    // (A control character is not text: a page or column break comes from the Insert and Layout commands, never from a byte of a file.)
    QString kept;
    kept.reserve(text.size());
    for (const QChar ch : std::as_const(text)) {
        const ushort u = ch.unicode();
        if ((u < 0x20 && u != '\t' && u != '\n') || (u >= 0x7F && u <= 0x9F) || u == 0x2028 || u == 0x2029) continue;
        kept += ch;
    }
    text = kept;
    if (text.count(QLatin1Char('\n')) + 1 > kMostInsertedParagraphs)
        return fail(QCoreApplication::translate("jp::write::InsertText", "That file has more than %1 lines, which is more than can be put in at once.").arg(QLocale().toString(kMostInsertedParagraphs)));
    if (text.isEmpty()) return fail(QCoreApplication::translate("jp::write::InsertText", "That file has no text."));
    insertText(doc, c, text);
    return true;
}

static const QStringList &rtfFormats()
{
    static const QStringList f = {QStringLiteral("text/rtf"), QStringLiteral("application/rtf"), QStringLiteral("text/richtext"),
                                  QStringLiteral("application/x-qt-windows-mime;value=\"Rich Text Format\"")};
    return f;
}

QByteArray rtfOfMime(const QMimeData *mime)
{
    if (!mime) return {};
    for (const QString &f : rtfFormats()) {
        if (!mime->hasFormat(f)) continue;
        const QByteArray bytes = mime->data(f);
        if (bytes.size() <= kMostPastedRtf && office::rtf::looksLikeRtf(bytes)) return bytes;
    }
    return {};
}

bool hasRtfFormat(const QMimeData *mime)
{
    if (!mime) return false;
    const QStringList have = mime->formats();
    for (const QString &f : rtfFormats())
        if (have.contains(f)) return true;
    return false;
}

bool clipIsFromSpreadsheet(const QMimeData *mime)
{
    if (!mime) return false;
    // (a spreadsheet puts its cells on the clipboard in a format of its own beside the page, or marks its page: a cell value attribute, a cell class that is numbered, or the sheets' own tag)
    static const QStringList formats = {QStringLiteral("application/x-jeffcrunch-cells"), QStringLiteral("XML Spreadsheet"), QStringLiteral("Biff"), QStringLiteral("Csv"), QStringLiteral("Sylk"),
                                        QStringLiteral("application/x-libreoffice-tsvc")};
    for (const QString &have : mime->formats())
        for (const QString &f : formats)
            if (have.contains(f, Qt::CaseInsensitive)) return true;
    if (!mime->hasHtml()) return false;
    static const QRegularExpression marks(QStringLiteral("(?<![\\w-])(?:sdval|sdnum)\\s*=|data-sheets-|class\\s*=\\s*[\"']?xl\\d|<google-sheets-html-origin"), QRegularExpression::CaseInsensitiveOption);
    return marks.match(mime->html().left(1 << 16)).hasMatch();
}

QString safeClipHtml(const QString &html)
{
    // (the addresses a page may name: data: and http(s): only; anything else, such as file:, a bare path, or a UNC name, goes)
    static const QRegularExpression img(QStringLiteral("<img\\b[^>]*>"), QRegularExpression::CaseInsensitiveOption);
    // (an attribute name starts after a space, a quote, or a slash: "data-src" and "xsrc" are other attributes, so "\\b" was not enough; every src counts)
    static const QRegularExpression src(QStringLiteral("(?<![\\w-])src\\s*=\\s*(?:\"([^\"]*)\"|'([^']*)'|([^\\s>]+))"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression urlFn(QStringLiteral("url\\(\\s*(['\"]?)\\s*(?!data:|https?:)[^)]*\\)"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression background(QStringLiteral("(?<![\\w-])background\\s*=\\s*(?:\"([^\"]*)\"|'([^']*)'|([^\\s>]+))"), QRegularExpression::CaseInsensitiveOption);
    auto allowed = [](const QString &address) {
        const QString a = address.trimmed().toLower();
        return a.startsWith(QLatin1String("data:")) || a.startsWith(QLatin1String("http://")) || a.startsWith(QLatin1String("https://"));
    };
    auto addressOf = [](const QRegularExpressionMatch &m) { return m.captured(1).isNull() ? (m.captured(2).isNull() ? m.captured(3) : m.captured(2)) : m.captured(1); };
    QString out;
    out.reserve(html.size());
    qsizetype last = 0;
    auto it = img.globalMatch(html);
    while (it.hasNext()) {
        const auto m = it.next();
        out += QStringView(html).mid(last, m.capturedStart() - last);
        last = m.capturedEnd();
        // (kept only when it names a picture and every src it has is allowed: a second src, or one hidden after a data-src, can't slip a file in)
        bool any = false, ok = true;
        auto sit = src.globalMatch(m.captured());
        while (sit.hasNext()) {
            const auto s = sit.next();
            any = true;
            ok = ok && allowed(addressOf(s));
        }
        if (any && ok) out += m.captured();
    }
    out += QStringView(html).mid(last);
    out.replace(urlFn, QStringLiteral("none"));
    QString plain;
    qsizetype from = 0;
    auto bit = background.globalMatch(out);
    while (bit.hasNext()) {
        const auto m = bit.next();
        plain += QStringView(out).mid(from, m.capturedStart() - from);
        from = m.capturedEnd();
        if (allowed(addressOf(m))) plain += m.captured();
    }
    plain += QStringView(out).mid(from);
    return plain;
}

bool clipFromRtf(const QByteArray &bytes, Clip *out, QString *problem)
{
    if (bytes.size() > kMostPastedRtf) return false;
    std::unique_ptr<WriteDoc> other = WriteDoc::fromRtf(bytes, problem);
    if (!other || other->story()->blockCount() > kMostInsertedParagraphs) return false;
    QTextCursor all(other->story());
    all.setPosition(0);
    all.setPosition(editableEnd(other->story()), QTextCursor::KeepAnchor);
    if (!all.hasSelection()) return false;
    *out = copySelection(*other, all);
    return !out->isEmpty();
}

QString clipTableTooLargeNote()
{
    return QCoreApplication::translate("jp::write::Tables", "The table on the clipboard is larger than JeffWrite pastes as a table, so it was pasted as words.");
}

bool clipFromHtmlTable(const QString &html, Clip *out, QString *leftOut, int widthTwips)
{
    office::wml::ClipPage table;
    office::wml::ClipRefusal why = office::wml::ClipRefusal::None;
    if (!office::wml::readClipPage(html, &table, widthTwips, &why)) {
        if (leftOut) *leftOut = why == office::wml::ClipRefusal::TooLarge ? clipTableTooLargeNote() : QString();
        return false;
    }
    std::unique_ptr<WriteDoc> other = WriteDoc::fromWml(std::move(table.doc));
    if (!other) return false;
    QTextCursor all(other->story());
    all.setPosition(0);
    all.setPosition(editableEnd(other->story()), QTextCursor::KeepAnchor);
    if (!all.hasSelection()) return false;
    *out = copySelection(*other, all);
    if (out->isEmpty() || out->tables.isEmpty()) return false;
    if (leftOut) {
        QStringList said;
        if (table.leftOutPictures) said << QCoreApplication::translate("jp::write::Tables", "Pictures in the pasted cells were left out.");
        if (table.cutSize) said << QCoreApplication::translate("jp::write::Tables", "Some of the pasted cells were left out: a pasted table has at most %1 rows and %2 columns, and the tables of one paste at most %3 cells.").arg(office::wml::kMostClipRows).arg(office::wml::kMostClipColumns).arg(office::wml::kMostClipLookCells);
        if (table.cutText) said << QCoreApplication::translate("jp::write::Tables", "Some of the words in the pasted tables were left out: a paste can hold at most %1 characters and %2 paragraphs in its tables.").arg(office::wml::kMostClipPageChars).arg(office::wml::kMostClipPageParagraphs);
        if (table.cutNesting) said << QCoreApplication::translate("jp::write::Tables", "Some tables inside tables were left out: a table can stand at most %1 levels deep.").arg(office::wml::kMaxTableDepth);
        *leftOut = said.join(QLatin1Char(' '));
    }
    return true;
}

} // namespace jp::write
