#include "core/proofops.h"

#include "core/editops.h"
#include "core/pictureops.h"
#include "core/wordformat.h"
#include "core/writeprops.h"
#include "text/textprops.h"

#include <QRegularExpression>
#include <QTextBlock>

namespace jp::write {

namespace {

void addTo(WordStats &s, const QTextDocument *story, int from, int to, bool withEndnotes)
{
    for (QTextBlock b = story->findBlock(from); b.isValid() && b.position() < to; b = b.next()) {
        if (!withEndnotes && b.blockFormat().hasProperty(prop::EndnoteBlock)) continue;
        bool any = false, in = false;
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment f = it.fragment();
            const int fs = std::max(f.position(), from), fe = std::min(f.position() + f.length(), to);
            if (fs >= fe) continue;
            const QTextCharFormat cf = f.charFormat();
            if (cf.boolProperty(tp::HiddenText) || cf.hasProperty(prop::TrackedDeleted)) {
                in = false;
                continue;
            }
            if (isAtom(cf)) {
                in = false;
                continue;
            }
            for (const QChar ch : f.text().mid(fs - f.position(), fe - fs)) {
                if (ch == QChar::ObjectReplacementCharacter) continue;
                const bool space = ch.isSpace();
                ++s.charactersWithSpaces;
                if (!space) {
                    ++s.charactersNoSpaces;
                    if (!in) ++s.words;
                    any = true;
                }
                in = !space;
            }
        }
        if (any) ++s.paragraphs;
    }
}

} // namespace

WordStats countWordsIn(const QTextDocument *story, int from, int to, bool withEndnotes)
{
    WordStats s;
    addTo(s, story, from, to < 0 ? story->characterCount() : to, withEndnotes);
    return s;
}

// The lines of the text's pages that hold part of [from, to).
static int linesBetween(WriteDoc &doc, int from, int to)
{
    const WriteDoc::PrintLayout printPages(doc);
    flow::Paginator &pager = doc.pager();
    const int pages = pager.pageCount();
    int n = 0;
    for (int i = 0; i < pages; ++i)
        for (const auto &line : pager.lines(i))
            if (line.end > from && line.pos < to) ++n;
    return n;
}

// The words of the text boxes and shapes in `story` (the text, a note, or the words of a box, whose own boxes are looked at too, down to kMostBoxDepth), added to `s`; `*counted` is the boxes read so far in
// all, and no more than kMostCountedBoxes are read.
static void addBoxesOf(WriteDoc &doc, const QTextDocument *story, WordStats &s, int *counted, int depth)
{
    for (QTextBlock b = story->begin(); b.isValid() && *counted < kMostCountedBoxes; b = b.next())
        for (QTextBlock::iterator it = b.begin(); !it.atEnd() && *counted < kMostCountedBoxes; ++it) {
            const QTextFragment f = it.fragment();
            if (!f.charFormat().hasProperty(prop::Atom) || f.charFormat().hasProperty(prop::TrackedDeleted) || f.charFormat().boolProperty(tp::HiddenText)) continue;
            for (int i = 0; i < int(f.length()) && *counted < kMostCountedBoxes; ++i) {
                if (!isDrawnObjectAt(story, f.position() + i)) continue;
                const PictureInfo info = pictureAt(doc, story, f.position() + i);
                if (!info.valid || !info.editable || (info.kind != DrawnKind::Shape && info.kind != DrawnKind::TextBox)) continue;
                ++*counted;
                const std::unique_ptr<QTextDocument> words = textBoxStory(doc, f.position() + i, nullptr, false, story);
                if (!words) continue;
                addTo(s, words.get(), 0, words->characterCount(), true);
                if (depth < kMostBoxDepth) addBoxesOf(doc, words.get(), s, counted, depth + 1);
            }
        }
}

WordStats countWords(WriteDoc &doc, const QTextCursor &selection, bool notes, bool boxes)
{
    WordStats s;
    const QTextDocument *story = selection.document() ? selection.document() : doc.story();
    if (selection.hasSelection()) {
        addTo(s, story, selection.selectionStart(), selection.selectionEnd(), notes);
        if (story == doc.story()) s.lines = linesBetween(doc, selection.selectionStart(), selection.selectionEnd());
        return s;
    }
    addTo(s, doc.story(), 0, doc.story()->characterCount(), notes);
    s.lines = linesBetween(doc, 0, doc.story()->characterCount());
    int counted = 0;
    if (boxes) addBoxesOf(doc, doc.story(), s, &counted, 0);
    if (notes)
        for (const int id : doc.citedFootnotes())
            if (const QTextDocument *note = doc.editableFootnote(id)) {
                addTo(s, note, 0, note->characterCount(), true);
                if (boxes) addBoxesOf(doc, note, s, &counted, 0);
            }
    return s;
}

QString proofingLanguageAt(WriteDoc &doc, const QTextCursor &c)
{
    QTextCursor at = c;
    if (at.hasSelection()) at.setPosition(at.selectionStart() + 1);
    const QString own = at.charFormat().stringProperty(tp::Language);
    if (!own.isEmpty()) return own;
    const QString doc_ = doc.proofingLanguage();
    return doc_.isEmpty() ? QStringLiteral("en-US") : doc_;
}

QTextCharFormat withProofingLanguage(QTextCharFormat f, const QString &tag)
{
    using office::wml::RawChild;
    f.clearProperty(tp::AutoLanguage);   // (a language set here is the person's; the program's own guess sets the mark again, setAutomaticLanguage)
    QVector<RawChild> extra = f.hasProperty(prop::RawRPr) ? unpackRaw(storedBytes(f, prop::RawRPr)) : QVector<RawChild>();
    QByteArray element;
    for (int i = 0; i < extra.size(); ++i) {
        if (extra.at(i).xml.startsWith("<w:lang")) {
            element = extra.at(i).xml;
            extra.removeAt(i);
            break;
        }
    }
    if (tag.isEmpty()) {
        f.clearProperty(tp::Language);
    } else {
        QByteArray fresh;
        const QString safe = QString(tag).remove(QRegularExpression(QStringLiteral("[^A-Za-z0-9-]")));
        if (element.isEmpty()) {
            fresh = "<w:lang w:val=\"" + safe.toUtf8() + "\"/>";
        } else {
            // (The other attributes of the element stay: the East Asian and right-to-left languages.)
            static const QRegularExpression val(QStringLiteral("(\\sw:val=\")[^\"]*(\")"));
            QString text = QString::fromUtf8(element);
            if (val.match(text).hasMatch()) text.replace(val, QStringLiteral("\\1") + safe + QStringLiteral("\\2"));
            else text.replace(QStringLiteral("<w:lang"), QStringLiteral("<w:lang w:val=\"") + safe + QStringLiteral("\""));
            fresh = text.toUtf8();
        }
        const int rank = office::wml::runChildRank("lang");
        int at = 0;
        while (at < extra.size() && extra.at(at).rank <= rank) ++at;
        extra.insert(at, RawChild{rank, fresh});
        f.setProperty(tp::Language, tag);
    }
    if (extra.isEmpty()) f.clearProperty(prop::RawRPr);
    else setStored(f, prop::RawRPr, packRaw(extra));
    return f;
}

void setProofingLanguage(WriteDoc &doc, QTextCursor &c, const QString &tag)
{
    changeCharFormat(doc, c, [&](QTextCharFormat &f) { f = withProofingLanguage(f, tag); });
}

void setAutomaticLanguage(WriteDoc &doc, QTextCursor &c, const QString &tag)
{
    changeCharFormat(doc, c, [&](QTextCharFormat &f) {
        f = withProofingLanguage(f, tag);
        if (!tag.isEmpty()) f.setProperty(tp::AutoLanguage, true);
    });
}

bool automaticLanguage(const QTextCharFormat &f) { return f.boolProperty(tp::AutoLanguage) && !f.stringProperty(tp::Language).isEmpty(); }

void forgetAutomaticLanguage(WriteDoc &doc, QTextCursor &c)
{
    if (c.hasSelection() || !automaticLanguage(c.charFormat())) return;
    c.joinPreviousEditBlock();   // (part of Enter's own step)
    changeCharFormat(doc, c, [](QTextCharFormat &f) { f = withProofingLanguage(f, QString()); });
    // (an empty paragraph's own character format is what the status bar and the next typed letter read)
    if (c.block().length() <= 1 && automaticLanguage(c.blockCharFormat())) c.setBlockCharFormat(withProofingLanguage(c.blockCharFormat(), QString()));
    c.endEditBlock();
}

void setNoProof(WriteDoc &doc, QTextCursor &c, bool noProof)
{
    changeCharFormat(doc, c, [&](QTextCharFormat &f) {
        if (noProof) f.setProperty(tp::NoProof, true);
        else f.clearProperty(tp::NoProof);
    });
}

bool noProofAt(const QTextCursor &c)
{
    return allSelected(c, [](const QTextCharFormat &f) { return f.boolProperty(tp::NoProof); });
}

} // namespace jp::write
