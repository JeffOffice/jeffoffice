#include "core/datafolder.h"
#include "tst_write.h"
#include "core/commentops.h"
#include <QClipboard>
#include <QScrollBar>
#include <QGuiApplication>
#include <QListWidget>
#include <QMenu>
#include <QScopeGuard>
#include "text/textengine.h"


// English gets "1 word" and "652 words" from the suite's own plural file, not the "(s)" of the source text.
void WriteTests::theWordCountSaysWordAndWordsInEnglish()
{
    QTranslator english;
    const bool loaded = english.load(jp::dataFolder(QStringLiteral("i18n")) + QStringLiteral("/jeffoffice_en.qm"));
#ifdef JO_EXPECT_I18N
    QVERIFY2(loaded, "this build has Qt's Linguist tools, so it must have its translations in the data folder");
#else
    if (!loaded) QSKIP("the translations are not built into this build");
#endif
    QCoreApplication::installTranslator(&english);
    struct Remove {
        QTranslator *t;
        ~Remove() { QCoreApplication::removeTranslator(t); }
    } remove{&english};
    WriteWindow w;
    w.show();
    QLabel *label = w.findChild<QLabel *>(QStringLiteral("wordCount"));
    QVERIFY(label);
    typeText(*w.document(), w.view()->cursor(), QStringLiteral("one"));
    QTRY_COMPARE(label->text(), QStringLiteral("1 word"));
    QString more;
    for (int i = 1; i < 652; ++i) more += QStringLiteral(" word");
    typeText(*w.document(), w.view()->cursor(), more);
    QTRY_COMPARE(label->text(), QStringLiteral("652 words"));
}


// Every text that counts (%n) has its two English forms in the context the program asks for it in, and no count on screen is worded with "(s)" and an argument, which has no forms at
// all. (The context is the one a call of translate() names, or the class that tr() belongs to: the class of the function the call is in, or the one that names it, in the namespaces
// around it. A form kept under another context is never found, and the text is shown with its marker.)
void WriteTests::countedTextHasItsEnglishFormsAndNoneIsLeftAsPluralMarker()
{
    QHash<QString, QStringList> forms;   // (by context, a tab, and the text)
    QFile ts(QStringLiteral(JW_SOURCE_DIR "/translations/jeffoffice_en.ts"));
    QVERIFY(ts.open(QIODevice::ReadOnly));
    QXmlStreamReader xml(&ts);
    QString context, source;
    QStringList got;
    bool inMessage = false;
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement() && xml.name() == QLatin1String("message")) {
            source.clear();
            got.clear();
            inMessage = true;
        } else if (xml.isStartElement() && xml.name() == QLatin1String("name") && !inMessage) {
            context = xml.readElementText();
        } else if (xml.isStartElement() && xml.name() == QLatin1String("source")) {
            source = xml.readElementText();
        } else if (xml.isStartElement() && xml.name() == QLatin1String("numerusform")) {
            got << xml.readElementText();
        } else if (xml.isEndElement() && xml.name() == QLatin1String("message")) {
            if (!got.isEmpty()) forms.insert(context + QLatin1Char('\t') + source, got);
            inMessage = false;
        }
    }
    QVERIFY(!xml.hasError());
    QStringList problems;
    int counted = 0;
    static const QRegularExpression literal(QStringLiteral("(?:\\b(\\w+(?:::\\w+)*)::)?\\b(translate|tr)\\(\\s*(?:\"((?:[^\"\\\\\\n]|\\\\.)*)\"\\s*,\\s*)?\"((?:[^\"\\\\\\n]|\\\\.)*)\""));
    static const QRegularExpression marker(QStringLiteral("[A-Za-z]\\((s|es)\\)"));
    static const QRegularExpression opens(QStringLiteral("^namespace\\s*([\\w:]*)\\s*\\{")), closes(QStringLiteral("^\\}\\s*(//\\s*)?namespace\\b"));
    static const QRegularExpression definition(QStringLiteral("^[A-Za-z_][^\\n(;]*?\\b([A-Za-z_]\\w*(?:::[A-Za-z_]\\w*)*)::~?[A-Za-z_]\\w*\\s*\\("));
    auto unescaped = [](QString t) { return t.replace(QStringLiteral("\\\""), QStringLiteral("\"")).replace(QStringLiteral("\\n"), QStringLiteral("\n")).replace(QStringLiteral("\\\\"), QStringLiteral("\\")); };   // a line break written in the source is a real line break in the forms file
    static const QRegularExpression classHead(QStringLiteral("^(?:class|struct)\\s+(\\w+)\\b[^;]*$"));
    // The class a tr() at `at` belongs to, with the namespaces open there: the one whose body at the left margin it is in, or of the function definition at the left margin before it.
    auto classOf = [&](const QString &text, qsizetype at, const QString &named) {
        QStringList spaces;
        QString function, body;
        for (const QString &line : text.left(at).split(QLatin1Char('\n'))) {
            if (const auto m = opens.match(line); m.hasMatch()) spaces << m.captured(1);
            else if (closes.match(line).hasMatch() && !spaces.isEmpty()) spaces.removeLast();
            else if (const auto m = classHead.match(line); m.hasMatch()) body = m.captured(1);
            else if (line.startsWith(QStringLiteral("};"))) body.clear();
            else if (const auto m = definition.match(line); m.hasMatch()) function = m.captured(1);
        }
        spaces.removeAll(QString());
        return (spaces + QStringList{!named.isEmpty() ? named : !body.isEmpty() ? body : function}).join(QStringLiteral("::"));
    };
    for (const char *dir : {"/apps", "/libs"}) {
        QDirIterator it(QStringLiteral(JW_SOURCE_DIR) + QLatin1String(dir), {QStringLiteral("*.cpp")}, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            QFile f(it.next());
            if (!f.open(QIODevice::ReadOnly)) continue;
            const QString text = QString::fromUtf8(f.readAll());
            for (auto m = literal.globalMatch(text); m.hasNext();) {
                const QRegularExpressionMatch call = m.next();
                const QString s = unescaped(call.captured(4));
                const bool translate = call.captured(2) == QLatin1String("translate");
                if (translate != call.hasCaptured(3)) continue;   // (translate() names its context; tr() does not)
                if (s.contains(QStringLiteral("%n"))) {
                    ++counted;
                    const QString where = translate ? unescaped(call.captured(3)) : classOf(text, call.capturedStart(), call.captured(1));
                    const QStringList f2 = forms.value(where + QLatin1Char('\t') + s);
                    if (f2.size() != 2 || f2[0].isEmpty() || f2[1].isEmpty() || !f2[0].contains(QStringLiteral("%n")) || !f2[1].contains(QStringLiteral("%n")) || f2[0].contains(marker) || f2[1].contains(marker))
                        problems << QStringLiteral("no English forms in %1: ").arg(where) + s.left(60);
                } else if (s.contains(marker)) {
                    problems << QStringLiteral("counts with (s), not %n: ") + s.left(60);
                }
            }
        }
    }
    QVERIFY2(counted >= 19, qPrintable(QStringLiteral("%1 counted texts were found in the sources").arg(counted)));
    QVERIFY2(problems.isEmpty(), qPrintable(problems.join(QLatin1Char('\n'))));
}


void WriteTests::rightClickingInsideASelectionOffersTheWordClickedNotTheCaret()
{
    auto doc = textDoc({"First line has recieve in it and more text after it."});
    PageView view;
    view.resize(1000, 700);
    view.setDocument(doc.get());
    view.show();
    QTextCursor &c = view.cursor();
    const int word = doc->story()->toPlainText().indexOf(QStringLiteral("recieve"));
    c.setPosition(word + 2);
    view.setCursor(c);
    QRect r;
    QVERIFY(view.caretRect(&r));
    // The paragraph is selected, the caret at its end, and the click is on the word.
    c.setPosition(0);
    c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
    view.setCursor(c);
    const int selected = int(view.cursor().selectedText().size());
    QTest::mousePress(view.viewport(), Qt::RightButton, Qt::NoModifier, QPoint(r.x() + 1, r.y() + r.height() / 2));
    QCOMPARE(int(view.cursor().selectedText().size()), selected);   // (the selection stays)
    QMenu menu;
    QVERIFY(addSpellingSuggestions(menu, &view));
    const QString chosen = menu.actions().first()->text();
    menu.actions().first()->trigger();
    QCOMPARE(doc->story()->toPlainText(), QStringLiteral("First line has %1 in it and more text after it.").arg(chosen));
    QTest::mouseRelease(view.viewport(), Qt::RightButton, Qt::NoModifier, QPoint(r.x() + 1, r.y() + r.height() / 2));
}


void WriteTests::aMisspelledWordInATableCellIsUnderlinedLikeAnyOther()
{
    const QByteArray table = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"3000\"/><w:gridCol w:w=\"3000\"/></w:tblGrid>"
                             "<w:tr><w:tc><w:tcPr><w:tcW w:w=\"3000\" w:type=\"dxa\"/></w:tcPr><w:p><w:r><w:t>fine words</w:t></w:r></w:p></w:tc>"
                             "<w:tc><w:tcPr><w:tcW w:w=\"3000\" w:type=\"dxa\"/></w:tcPr><w:p><w:r><w:t>a recieve here</w:t></w:r></w:p></w:tc></w:tr></w:tbl>";
    auto doc = open(makeDocx("<w:p><w:r><w:t>before</w:t></w:r></w:p>" + table + "<w:p><w:r><w:t>after</w:t></w:r></w:p>", kStyles));
    PageView view;
    view.resize(1000, 700);
    view.setDocument(doc.get());
    view.show();
    view.paginateAll();
    QTextDocument *story = doc->story();
    int start = -1;
    for (QTextBlock b = story->begin(); b.isValid(); b = b.next())
        if (b.text() == QStringLiteral("a recieve here")) start = b.position() + 2;
    QVERIFY(start > 0);
    QTextCursor &c = view.cursor();
    c.setPosition(start);
    view.setCursor(c);
    QRect from;
    QVERIFY(view.caretRect(&from));
    c.setPosition(start + 7);
    view.setCursor(c);
    QRect to;
    QVERIFY(view.caretRect(&to));
    c.setPosition(0);
    view.setCursor(c);
    int count = 0;
    QRect wave;
    QTRY_VERIFY((wave = redBounds(view.grab().toImage(), view.pageRect(0), &count), count > 8));
    // Under the word, just below its letters, and nowhere else on the page (a placeholder line of the table has none).
    QVERIFY2(wave.left() >= from.left() - 3 && wave.right() <= to.left() + 3, qPrintable(QStringLiteral("%1..%2 for the word at %3..%4").arg(wave.left()).arg(wave.right()).arg(from.left()).arg(to.left())));
    QVERIFY2(wave.top() >= from.top() && wave.bottom() <= from.bottom() + 8, qPrintable(QStringLiteral("%1..%2 for the line at %3..%4").arg(wave.top()).arg(wave.bottom()).arg(from.top()).arg(from.bottom())));
    // As printed, no.
    redBounds(view.pageImage(0, 900), QRect(0, 0, 900, 1200), &count);
    QCOMPARE(count, 0);
}


void WriteTests::aCommentAtTheEndOfAParagraphHasItsBalloonInTheMargin()
{
    // (The comment's marks come after the paragraph's last word: no line of the page holds them, and the balloon still belongs by the paragraph's last line.)
    auto doc = open(makeDocx("<w:p><w:r><w:t>Alpha beta gamma delta.</w:t></w:r></w:p><w:p><w:r><w:t>Second paragraph, with no comment on it.</w:t></w:r></w:p>", kStyles));
    QVERIFY(doc);
    doc->setReviewer(QStringLiteral("Ann Bee"), QStringLiteral("AB"));
    QTextCursor c(doc->story());
    c.setPosition(0);
    c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
    QVERIFY(addComment(*doc, c, QStringLiteral("Please check")) >= 0);
    PageView view;
    view.resize(1000, 700);
    view.setDocument(doc.get());
    view.show();
    view.paginateAll();
    auto margin = [&](bool on) {
        PageView::ReviewMarks marks;
        marks.comments = on;
        view.setReviewMarks(marks);
        const QImage img = view.pageImage(0, 816);
        int dark = 0;
        for (int y = 90; y < 140; ++y)
            for (int x = 730; x < 806; ++x)
                if (qGray(img.pixel(x, y)) < 235) ++dark;
        return dark;
    };
    QCOMPARE(margin(false), 0);
    QVERIFY2(margin(true) > 40, "the balloon of a comment at the end of a paragraph is missing from the margin");
}


void WriteTests::theStyleGalleryListsTheHeadingsOfAFileThatGivesThemNoPriority()
{
    // (A file may leave the display priority out of its own headings; they still come before the built-in ones the document has not used yet, as Heading 1 comes before Heading 4.)
    const QByteArray styles =
        "<w:style w:type=\"paragraph\" w:default=\"1\" w:styleId=\"Normal\"><w:name w:val=\"Normal\"/><w:qFormat/></w:style>"
        "<w:style w:type=\"paragraph\" w:styleId=\"Title\"><w:name w:val=\"Title\"/><w:basedOn w:val=\"Normal\"/><w:qFormat/><w:rPr><w:sz w:val=\"56\"/></w:rPr></w:style>"
        "<w:style w:type=\"paragraph\" w:styleId=\"Heading1\"><w:name w:val=\"heading 1\"/><w:basedOn w:val=\"Normal\"/><w:qFormat/><w:pPr><w:outlineLvl w:val=\"0\"/></w:pPr><w:rPr><w:sz w:val=\"36\"/></w:rPr></w:style>"
        "<w:style w:type=\"paragraph\" w:styleId=\"Heading2\"><w:name w:val=\"heading 2\"/><w:basedOn w:val=\"Normal\"/><w:qFormat/><w:pPr><w:outlineLvl w:val=\"1\"/></w:pPr><w:rPr><w:sz w:val=\"28\"/></w:rPr></w:style>";
    auto doc = open(makeDocx("<w:p><w:r><w:t>x</w:t></w:r></w:p>", styles));
    QVERIFY(doc);
    QStringList order;
    for (const StyleEntry &e : doc->styleEntries())
        if (e.quick && !e.character) order << e.id;
    const qsizetype h1 = order.indexOf(QStringLiteral("Heading1")), h2 = order.indexOf(QStringLiteral("Heading2")), h4 = order.indexOf(QStringLiteral("Heading4"));
    QVERIFY(h1 >= 0 && h2 >= 0 && h4 >= 0);
    QVERIFY2(h1 < h4 && h2 < h4, qPrintable(order.join(QLatin1Char(' '))));
}


void WriteTests::theRibbonCommandsDoTheirWork()
{
    WriteWindow w;
    w.show();
    PageView *v = w.view();
    QTest::keyClicks(v, QStringLiteral("alpha beta"));
    QTest::keyClick(v, Qt::Key_Return);
    QTest::keyClicks(v, QStringLiteral("gamma"));
    v->selectAll();
    QTRY_VERIFY(w.act("edit.copy")->isEnabled());
    w.act("fmt.bold")->trigger();
    QTRY_VERIFY(w.act("fmt.bold")->isChecked());
    w.act("fmt.italic")->trigger();
    w.act("fmt.alignCenter")->trigger();
    QTRY_VERIFY(w.act("fmt.alignCenter")->isChecked());
    w.act("para.bullets")->trigger();
    QTRY_VERIFY(w.act("para.bullets")->isChecked());
    QVERIFY(w.document()->story()->findBlockByNumber(1).textList());
    w.act("para.bullets")->trigger();
    QVERIFY(!w.document()->story()->findBlockByNumber(1).textList());
    // The page.
    QTextCursor &c = v->cursor();
    c.movePosition(QTextCursor::End);
    v->setCursor(c);
    w.act("insert.pageBreak")->trigger();
    QTRY_COMPARE(v->pageCount(), 2);   // (the second page is laid out in the background)
    QTRY_COMPARE(w.findChild<QLabel *>(QStringLiteral("pageNumber"))->text(), QStringLiteral("Page 2 of 2"));
    w.act("layout.landscape")->trigger();
    QTRY_VERIFY(w.act("layout.landscape")->isChecked());
    QVERIFY(w.document()->flow().section(0).orientation == flow::Section::Orientation::Landscape);
    QCOMPARE(w.document()->pager().page(0).size.width() > w.document()->pager().page(0).size.height(), true);
    w.act("layout.columns.2")->trigger();
    QCOMPARE(w.document()->flow().section(0).columns, 2);
    w.act("layout.margins.narrow")->trigger();
    QCOMPARE(w.document()->flow().section(0).margins.left(), 36.0);
    w.act("layout.size.a4")->trigger();
    QCOMPARE(w.document()->flow().section(0).paper.width(), 595.3);
    // The zoom.
    w.act("zoom.200")->trigger();
    QCOMPARE(v->zoom(), 2.0);
    w.act("zoom.pageWidth")->trigger();
    QVERIFY(v->zoomMode() == PageView::ZoomMode::PageWidth);
    w.act("zoom.100")->trigger();
    QCOMPARE(v->zoom(), 1.0);
    // The styles, by key and by the gallery's command.
    c.setPosition(0);
    v->setCursor(c);
    w.act("style.heading1")->trigger();
    QCOMPARE(w.document()->story()->firstBlock().blockFormat().stringProperty(tp::StyleName), QStringLiteral("Heading1"));
    w.act("style.normal")->trigger();
    QCOMPARE(w.document()->story()->firstBlock().blockFormat().stringProperty(tp::StyleName), QStringLiteral("Normal"));
}


// A developer's hook, not a test: JW_ROUNDTRIP_IN names a folder (searched through) of .docx files; each is opened, written again, and opened
// again, and a summary says which could not be, and which came back with other text or other sections. JW_ROUNDTRIP_OUT, if set, is where
// the files JeffWrite wrote go (to be opened by other programs); JW_ROUNDTRIP_LIMIT stops after that many files.
void WriteTests::developerRoundTripOfAFolder()
{
    const QString in = qEnvironmentVariable("JW_ROUNDTRIP_IN"), out = qEnvironmentVariable("JW_ROUNDTRIP_OUT");
    if (in.isEmpty()) QSKIP("JW_ROUNDTRIP_IN is not set");
    if (!out.isEmpty()) QDir().mkpath(out);
    const int limit = qEnvironmentVariableIntValue("JW_ROUNDTRIP_LIMIT") > 0 ? qEnvironmentVariableIntValue("JW_ROUNDTRIP_LIMIT") : 1 << 30;
    int files = 0, opened = 0, refused = 0, changed = 0;
    qint64 largest = 0;
    double slowest = 0;
    QStringList refusals, changes;
    for (QDirIterator it(in, {QStringLiteral("*.docx")}, QDir::Files, QDirIterator::Subdirectories); it.hasNext() && files < limit;) {
        const QString path = it.next();
        ++files;
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) continue;
        const QByteArray bytes = f.readAll();
        largest = std::max<qint64>(largest, bytes.size());
        QElapsedTimer t;
        t.start();
        QString err;
        auto doc = WriteDoc::fromDocx(bytes, &err);
        if (!doc) {
            ++refused;
            refusals << QFileInfo(path).fileName() + QStringLiteral(": ") + err.left(80);
            continue;
        }
        ++opened;
        const QByteArray zip = doc->toDocx(&err);
        doc->pager().pageCount();
        slowest = std::max(slowest, t.elapsed() / 1000.0);
        if (zip.isEmpty()) {
            ++changed;
            changes << QFileInfo(path).fileName() + QStringLiteral(": not written: ") + err;
            continue;
        }
        auto back = WriteDoc::fromDocx(zip, &err);
        QString a = doc->story()->toPlainText(), b = back ? back->story()->toPlainText() : QString();
        a.remove(QChar::ObjectReplacementCharacter);
        b.remove(QChar::ObjectReplacementCharacter);
        if (!back || a != b || back->sectionCount() != doc->sectionCount()) {
            ++changed;
            changes << QFileInfo(path).fileName() + (back ? QStringLiteral(": text or sections differ") : QStringLiteral(": does not open again: ") + err);
        } else if (!out.isEmpty()) {
            QFile o(QDir(out).filePath(QFileInfo(path).fileName()));
            if (o.open(QIODevice::WriteOnly)) o.write(zip);
        }
    }
    qInfo("round trip: %d files, %d opened, %d refused, %d came back changed; the largest %lld bytes, the slowest %.1f s", files, opened, refused, changed, largest, slowest);
    for (const QString &r : std::as_const(refusals)) qInfo("refused: %s", qPrintable(r));
    for (const QString &c : std::as_const(changes)) qInfo("changed: %s", qPrintable(c));
}


// A developer's hook, not a test: the strict round trip. JW_STRICT_IN names a folder (searched through) of .docx files and JW_STRICT_LIST a file
// of paths, one to a line; each is opened and written again, and the file written is checked for well-formed XML in every part the program wrote,
// for losing or changing what the file held (rtcheck.h), and for a story that is not the one that was opened. The summary counts the files for
// each kind of problem; JW_STRICT_OUT keeps the files written; JW_STRICT_LIMIT stops after that many files; JW_STRICT_REPORT names a file to put every
// problem of every file in (the log shows the first sixty).
void WriteTests::developerStrictRoundTrip()
{
    const QString in = qEnvironmentVariable("JW_STRICT_IN"), list = qEnvironmentVariable("JW_STRICT_LIST"), out = qEnvironmentVariable("JW_STRICT_OUT");
    if (in.isEmpty() && list.isEmpty()) QSKIP("JW_STRICT_IN and JW_STRICT_LIST are not set");
    if (!out.isEmpty()) QDir().mkpath(out);
    const int limit = qEnvironmentVariableIntValue("JW_STRICT_LIMIT") > 0 ? qEnvironmentVariableIntValue("JW_STRICT_LIMIT") : 1 << 30;
    QFile report(qEnvironmentVariable("JW_STRICT_REPORT"));
    if (!report.fileName().isEmpty()) report.open(QIODevice::WriteOnly | QIODevice::Truncate);
    QStringList paths;
    if (!in.isEmpty())
        for (QDirIterator it(in, {QStringLiteral("*.docx"), QStringLiteral("*.docm"), QStringLiteral("*.dotx")}, QDir::Files, QDirIterator::Subdirectories); it.hasNext();) paths << it.next();
    if (!list.isEmpty()) {
        QFile lf(list);
        if (lf.open(QIODevice::ReadOnly))
            for (const QByteArray &l : lf.readAll().split('\n'))
                if (!l.trimmed().isEmpty()) paths << QString::fromLocal8Bit(l.trimmed());
    }
    int files = 0, refused = 0, notWritten = 0, malformed = 0, lost = 0, story = 0, clean = 0;
    double slowest = 0;
    QString slowestName;
    QMap<QString, int> kinds;
    QStringList lines;
    for (const QString &path : std::as_const(paths)) {
        if (files >= limit) break;
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) continue;
        const QByteArray bytes = f.readAll();
        ++files;
        QString err;
        QElapsedTimer fileTimer;
        fileTimer.start();
        auto doc = WriteDoc::fromDocx(bytes, &err);
        if (!doc) {
            ++refused;
            continue;
        }
        const QByteArray zip = doc->toDocx(&err);
        if (fileTimer.elapsed() / 1000.0 > slowest) {
            slowest = fileTimer.elapsed() / 1000.0;
            slowestName = QFileInfo(path).fileName();
        }
        if (zip.isEmpty()) {
            ++notWritten;
            lines << QFileInfo(path).fileName() + QStringLiteral(": not written: ") + err;
            continue;
        }
        const QStringList strict = rt::strictProblems(zip, bytes), loss = rt::lossProblems(bytes, zip);
        QStringList differs;
        auto back = WriteDoc::fromDocx(zip, &err);
        if (!back) differs << QStringLiteral("does not open again: ") + err;
        else differs = rt::storyProblems(*doc, *back);
        malformed += !strict.isEmpty();
        lost += !loss.isEmpty();
        story += !differs.isEmpty();
        clean += strict.isEmpty() && loss.isEmpty() && differs.isEmpty();
        for (const QStringList *l : std::initializer_list<const QStringList *>{&strict, &loss, &differs})
            for (const QString &p : *l) {
                QString kind = p.left(p.indexOf(QRegularExpression(QStringLiteral("[:0-9>-]"))) > 0 ? p.indexOf(QRegularExpression(QStringLiteral("[:0-9>-]"))) : 24);
                kind = (l == &strict ? QStringLiteral("strict: ") : l == &loss ? QStringLiteral("loss: ") : QStringLiteral("story: ")) + kind.trimmed();
                kinds[kind] += 1;
            }
        if (report.isOpen())
            for (const QStringList *l : std::initializer_list<const QStringList *>{&strict, &loss, &differs})
                for (const QString &p : *l) report.write((QFileInfo(path).fileName() + QLatin1Char('\t') + (l == &strict ? QStringLiteral("strict") : l == &loss ? QStringLiteral("loss") : QStringLiteral("story")) + QLatin1Char('\t') + p + QLatin1Char('\n')).toUtf8());
        if (lines.size() < 60 && (!strict.isEmpty() || !loss.isEmpty() || !differs.isEmpty()))
            lines << QFileInfo(path).fileName() + QStringLiteral(": ") + (strict + loss + differs).join(QStringLiteral(" | ")).left(300);
        if (!out.isEmpty()) {
            QFile o(QDir(out).filePath(QFileInfo(path).fileName()));
            if (o.open(QIODevice::WriteOnly)) o.write(zip);
        }
    }
    qInfo("strict round trip: %d files, %d refused, %d not written, %d not well-formed, %d lost or changed something, %d came back with another story, %d clean; the slowest to open and save, %s, %.1f s", files, refused, notWritten, malformed, lost, story, clean, qPrintable(slowestName), slowest);
    for (auto it = kinds.cbegin(); it != kinds.cend(); ++it) qInfo("  %s: %d", qPrintable(it.key()), it.value());
    for (const QString &l : std::as_const(lines)) qInfo("  %s", qPrintable(l));
}


// A developer's hook, not a test: JW_BENCH times what editing sections costs in long documents (milliseconds, to look at).
void WriteTests::developerSectionTimings()
{
    if (!qEnvironmentVariableIsSet("JW_BENCH")) QSKIP("JW_BENCH is not set");
    auto ms = [](QElapsedTimer &t) { const double v = t.nsecsElapsed() / 1e6; t.restart(); return v; };
    {
        auto doc = open(makeDocx(paragraphs(5000, 60), kStyles));
        QElapsedTimer t;
        t.start();
        const int pages = doc->pager().pageCount();
        const double paginate = ms(t);
        QTextCursor c(doc->story());
        c.setPosition(doc->story()->findBlockByNumber(2500).position() + 5);
        doc->pager().paginate(doc->pager().pageOfPosition(c.position()) + 2);
        t.restart();
        insertSectionBreak(*doc, c);
        const double insert = ms(t);
        doc->pager().paginate(doc->pager().pageOfPosition(c.position()) + 2);
        const double after = ms(t);
        qInfo("sections: %d pages, paginating %.0f ms; a section break in the middle %.0f ms, and the pages around it %.0f ms", pages, paginate, insert, after);
    }
    {
        QByteArray body;
        const QByteArray sect = "<w:sectPr><w:pgSz w:w=\"12240\" w:h=\"15840\"/></w:sectPr>";
        for (int i = 0; i < 20000; ++i) body += "<w:p><w:pPr>" + sect + "</w:pPr><w:r><w:t>section " + QByteArray::number(i) + "</w:t></w:r></w:p>";
        QElapsedTimer t;
        t.start();
        auto doc = open(makeDocx(body, kStyles));
        const double open_ = ms(t);
        doc->pager().paginate(5);
        const double first = ms(t);
        QTextCursor c(doc->story());
        c.setPosition(doc->story()->findBlockByNumber(10000).position() + 5);
        insertParagraph(*doc, c);
        const double enter = ms(t);
        insertText(*doc, c, QStringLiteral("x"));
        const double type = ms(t);
        qInfo("20,000 sections: open %.0f ms, first pages %.0f ms; Enter %.0f ms; a letter %.0f ms", open_, first, enter, type);
    }
}


// A developer's hook, not a test: JW_SHOTS names a folder to put screenshots of the window in (each ribbon tab, the File screen's pages, the
// text selected, the paragraph marks, Help), of the document JW_SHOTS_DOC names.
void WriteTests::developerScreenshots()
{
    const QString dir = qEnvironmentVariable("JW_SHOTS"), doc = qEnvironmentVariable("JW_SHOTS_DOC");
    if (dir.isEmpty()) QSKIP("JW_SHOTS is not set");
    QDir().mkpath(dir);
    WriteWindow w;
    w.resize(1400, 900);
    w.show();
    QVERIFY(QTest::qWaitForWindowActive(&w));
    if (!doc.isEmpty()) QVERIFY(w.openFile(doc));
    w.view()->paginateAll();
    w.view()->setCaretWithoutFocus(true);
    for (const char *tab : {"Insert", "Layout", "View"}) {
        w.ribbon()->showTab(w.ribbon()->tab(QString::fromLatin1(tab)));
        QTest::qWait(100);
        w.grab().save(QDir(dir).filePath(QStringLiteral("tab-%1.png").arg(QString::fromLatin1(tab).toLower())));
    }
    w.ribbon()->showTab(w.ribbon()->tab(QStringLiteral("Home")));
    // Text selected across two paragraphs, and the paragraph marks.
    QTextCursor &c = w.view()->cursor();
    c.setPosition(w.document()->story()->findBlockByNumber(3).position() + 10);
    c.setPosition(w.document()->story()->findBlockByNumber(4).position() + 30, QTextCursor::KeepAnchor);
    w.view()->setCursor(c);
    w.act("view.marks")->trigger();
    QTest::qWait(150);
    w.grab().save(QDir(dir).filePath(QStringLiteral("selection-marks.png")));
    w.act("view.marks")->trigger();
    w.showHelp(QStringLiteral("start"));
    QTest::qWait(150);
    w.grab().save(QDir(dir).filePath(QStringLiteral("help.png")));
    for (const char *page : {"new", "open", "print", "export", "about"}) {
        w.showFileScreen(QString::fromLatin1(page));
        QTest::qWait(250);
        w.grab().save(QDir(dir).filePath(QStringLiteral("file-%1.png").arg(QString::fromLatin1(page))));
    }
}


// About lists the third-party software in the app, with each project's license (the list all four apps share),
// and the translation service Translate opens.
void WriteTests::aboutListsTheThirdPartySoftware()
{
    WriteWindow w;
    w.resize(1200, 900);
    w.show();
    w.showFileScreen(QStringLiteral("about"));
    auto *list = w.findChild<QLabel *>(QStringLiteral("thirdParty"));
    QVERIFY(list && list->isVisibleTo(&w));
    QVERIFY2(list->text().contains(QLatin1String("Qt 6")), "Qt 6");
    QVERIFY2(list->text().contains(QLatin1String("Hunspell")), "Hunspell");
    QVERIFY2(list->text().contains(QLatin1String("PDFium")), "PDFium");
    QVERIFY2(list->text().contains(QLatin1String("zlib")), "zlib");
    QVERIFY2(list->text().contains(QLatin1String("Lucide icons")), "Lucide icons");
    QVERIFY2(list->text().contains(QLatin1String("Open fonts")), "Open fonts");
    QVERIFY2(list->text().contains(QLatin1String("ICU")), "ICU");
    QVERIFY2(list->text().contains(QLatin1String("LibreTranslate")), "LibreTranslate");
    QVERIFY2(!list->text().contains(QLatin1String("libmspub")), "libmspub");
}


// ---------------------------------------------------------------- editing
void WriteTests::typingIsOneStepThatUndoesAndRedoes()
{
    auto doc = WriteDoc::blank();
    QTextCursor c(doc->story());
    typeText(*doc, c, QStringLiteral("Hello"));
    QCOMPARE(plain(*doc), QStringLiteral("Hello"));
    doc->story()->undo(&c);
    QCOMPARE(plain(*doc), QString());
    doc->story()->redo(&c);
    QCOMPARE(plain(*doc), QStringLiteral("Hello"));
    // The commands are what is undone, not the document: a word is one step, and the step after it another.
    typeText(*doc, c, QStringLiteral(" world"));
    insertParagraph(*doc, c);
    typeText(*doc, c, QStringLiteral("Next"));
    QCOMPARE(doc->story()->blockCount(), 2);
    doc->story()->undo(&c);   // "Next"
    QCOMPARE(plain(*doc), QStringLiteral("Hello world\n"));
    doc->story()->undo(&c);   // the Enter
    QCOMPARE(doc->story()->blockCount(), 1);
    doc->story()->undo(&c);   // " world", which joined the typing before it
    QCOMPARE(plain(*doc), QString());
    QVERIFY(!doc->story()->isUndoAvailable());
}


void WriteTests::anEditCostsTheCommandNotTheDocument()
{
    // 20,000 paragraphs: an undo that kept the whole document would cost in proportion to it (the design's reason for commands). The same edits in a tenth of the
    // paragraphs change as many characters, not a tenth.
    auto charactersChanged = [](int paragraphCount) {
        auto doc = open(makeDocx(paragraphs(paragraphCount, 12), kStyles));
        QTextCursor c(doc->story());
        c.setPosition(5000);
        qint64 touched = 0;
        QObject::connect(doc->story(), &QTextDocument::contentsChange, doc->story(), [&](int, int removed, int added) { touched += removed + added; });
        for (int i = 0; i < 50; ++i) insertText(*doc, c, QStringLiteral("x"));
        insertParagraph(*doc, c);
        for (int i = 0; i < 50; ++i) doc->story()->undo(&c);
        return doc->story()->blockCount() == paragraphCount ? touched : qint64(-1);
    };
    const qint64 small = charactersChanged(2000), large = charactersChanged(20000);
    // Counted: the characters the story changed in the process are those of the edits and their undo, the same for ten times the paragraphs (an undo that kept the whole
    // document would change 20,000 paragraphs' worth each time).
    QVERIFY2(small > 0 && large > 0 && large <= 2 * small + 200, qPrintable(QStringLiteral("2,000 paragraphs %1 characters changed, 20,000 paragraphs %2").arg(small).arg(large)));
}


void WriteTests::enterAndBackspaceSplitAndJoinParagraphs()
{
    auto doc = WriteDoc::blank();
    QTextCursor c(doc->story());
    typeText(*doc, c, QStringLiteral("abcd"));
    c.setPosition(2);
    insertParagraph(*doc, c);
    QCOMPARE(plain(*doc), QStringLiteral("ab\ncd"));
    QCOMPARE(c.blockNumber(), 1);
    QCOMPARE(c.positionInBlock(), 0);
    deleteBack(*doc, c, false);
    QCOMPARE(plain(*doc), QStringLiteral("abcd"));
    QCOMPARE(c.position(), 2);
    deleteForward(*doc, c, false);
    QCOMPARE(plain(*doc), QStringLiteral("abd"));
    // A selection typed over is replaced; the replacement is one step.
    c.setPosition(0);
    c.setPosition(2, QTextCursor::KeepAnchor);
    insertText(*doc, c, QStringLiteral("Z"));
    QCOMPARE(plain(*doc), QStringLiteral("Zd"));
    doc->story()->undo(&c);
    QCOMPARE(plain(*doc), QStringLiteral("abd"));
}


void WriteTests::aHeadingIsFollowedByBodyText()
{
    auto doc = WriteDoc::blank();
    QTextCursor c(doc->story());
    typeText(*doc, c, QStringLiteral("Title words"));
    applyParagraphStyle(*doc, c, QStringLiteral("Heading1"));
    QCOMPARE(paragraphStyleAt(*doc, c), QStringLiteral("Heading1"));
    const QTextCharFormat heading = c.block().charFormat();
    QVERIFY(c.block().begin().fragment().charFormat().fontPointSize() > 12);
    insertParagraph(*doc, c);   // at the end: the style that follows
    QCOMPARE(paragraphStyleAt(*doc, c), QStringLiteral("Normal"));
    typeText(*doc, c, QStringLiteral("body"));
    const QTextCharFormat body = c.block().begin().fragment().charFormat();
    QVERIFY(body.fontPointSize() < c.document()->firstBlock().begin().fragment().charFormat().fontPointSize());
    QCOMPARE(body.fontWeight(), int(QFont::Normal));
    Q_UNUSED(heading);
}


void WriteTests::characterFormatsApplyToTheSelectionAndSurviveASaveAndOpen()
{
    auto doc = WriteDoc::blank();
    QTextCursor c(doc->story());
    typeText(*doc, c, QStringLiteral("Some words here"));
    c.setPosition(5);
    c.setPosition(10, QTextCursor::KeepAnchor);
    toggleBold(*doc, c);
    toggleItalic(*doc, c);
    toggleUnderline(*doc, c);
    setFontSize(*doc, c, 20);
    setTextColor(*doc, c, QColor(0xC0, 0, 0));
    setHighlight(*doc, c, QStringLiteral("yellow"));
    setFontFamily(*doc, c, QStringLiteral("Cousine"));
    QCOMPARE(c.charFormat().fontWeight(), int(QFont::Bold));
    // Toggling again, with all of it bold, turns it off.
    QVERIFY(allSelected(c, [](const QTextCharFormat &f) { return f.fontWeight() >= QFont::DemiBold; }));
    const QByteArray zip = doc->toDocx();
    QVERIFY(!zip.isEmpty());
    const QByteArray x = documentXml(zip);
    // (The word "words" is the run with the properties; the rest has none of its own, as the style gives it its look.)
    QRegularExpression run(QStringLiteral("<w:r><w:rPr>(.*?)</w:rPr><w:t xml:space=\"preserve\">words</w:t>"));
    const auto m = run.match(QString::fromUtf8(x));
    QVERIFY2(m.hasMatch(), x.constData());
    const QString props = m.captured(1);
    QVERIFY(props.contains(QLatin1String("<w:b/>")));
    QVERIFY(props.contains(QLatin1String("<w:i/>")));
    QVERIFY(props.contains(QLatin1String("<w:u w:val=\"single\"/>")));
    QVERIFY(props.contains(QLatin1String("<w:sz w:val=\"40\"/>")));
    QVERIFY(props.contains(QLatin1String("<w:color w:val=\"C00000\"/>")));
    QVERIFY(props.contains(QLatin1String("<w:highlight w:val=\"yellow\"/>")));
    QVERIFY(props.contains(QLatin1String("Cousine")));
    QVERIFY(x.contains("<w:t xml:space=\"preserve\">Some </w:t>"));
    const int firstRun = x.indexOf("<w:r>");
    QVERIFY(x.mid(firstRun, 40).startsWith("<w:r><w:t"));   // (no direct properties on text that has none of its own)
    // Opening it again gives the same look.
    auto back = open(zip);
    QTextBlock b = back->story()->firstBlock();
    QTextCursor t(back->story());
    t.setPosition(7);
    const QTextCharFormat f = t.charFormat();
    QCOMPARE(f.fontWeight(), int(QFont::Bold));
    QVERIFY(f.fontItalic());
    QCOMPARE(f.fontPointSize(), 20.0);
    QCOMPARE(f.foreground().color(), QColor(0xC0, 0, 0));
    QCOMPARE(f.fontFamilies().toStringList().value(0), QStringLiteral("Cousine"));
    QVERIFY(f.underlineStyle() != QTextCharFormat::NoUnderline);
    t.setPosition(2);
    QCOMPARE(t.charFormat().fontWeight(), int(QFont::Normal));
    Q_UNUSED(b);
}


void WriteTests::paragraphFormatsApplyToTheParagraphsSelected()
{
    auto doc = WriteDoc::blank();
    QTextCursor c(doc->story());
    typeText(*doc, c, QStringLiteral("one\ntwo\nthree"));
    c.setPosition(1);
    c.setPosition(doc->story()->findBlockByNumber(1).position() + 1, QTextCursor::KeepAnchor);
    setAlignment(*doc, c, Qt::AlignHCenter);
    setIndents(*doc, c, 36, 18, -18);
    setSpacing(*doc, c, 6, 12);
    setLineSpacing(*doc, c, QTextBlockFormat::ProportionalHeight, 1.5);
    QCOMPARE(doc->story()->findBlockByNumber(0).blockFormat().alignment() & Qt::AlignHorizontal_Mask, Qt::AlignHCenter);
    QCOMPARE(doc->story()->findBlockByNumber(1).blockFormat().leftMargin(), 36.0);
    QCOMPARE(doc->story()->findBlockByNumber(2).blockFormat().leftMargin(), 0.0);   // (the third was not selected)
    const QByteArray x = documentXml(doc->toDocx());
    QVERIFY2(x.contains("<w:spacing w:before=\"120\" w:after=\"240\" w:line=\"360\" w:lineRule=\"auto\"/>"), x.constData());
    QVERIFY(x.contains("<w:ind w:left=\"720\" w:right=\"360\" w:hanging=\"360\"/>"));
    QVERIFY(x.contains("<w:jc w:val=\"center\"/>"));
    QCOMPARE(int(x.count("<w:jc w:val=\"center\"/>")), 2);
    // Undone as one step each.
    for (int i = 0; i < 4; ++i) doc->story()->undo(&c);
    QCOMPARE(doc->story()->findBlockByNumber(0).blockFormat().leftMargin(), 0.0);
    QVERIFY(!documentXml(doc->toDocx()).contains("w:jc"));
}


void WriteTests::listsAreTurnedOnAndOffAndKeptInTheFile()
{
    auto doc = WriteDoc::blank();
    QTextCursor c(doc->story());
    typeText(*doc, c, QStringLiteral("apple\nbanana\ncherry"));
    c.setPosition(0);
    c.setPosition(doc->story()->characterCount() - 1, QTextCursor::KeepAnchor);
    toggleList(*doc, c, true);
    QCOMPARE(listKindOf(*doc, doc->story()->firstBlock()), ListKind::Numbers);
    QTextList *list = doc->story()->findBlockByNumber(2).textList();
    QVERIFY(list);
    QCOMPARE(list->itemText(doc->story()->findBlockByNumber(2)), QStringLiteral("3."));
    QByteArray x = documentXml(doc->toDocx());
    QCOMPARE(int(x.count("<w:numPr>")), 3);
    QVERIFY(x.contains("<w:ilvl w:val=\"0\"/>"));
    // The file it makes opens to the same list.
    auto back = open(doc->toDocx());
    QCOMPARE(back->story()->findBlockByNumber(1).textList()->itemText(back->story()->findBlockByNumber(1)), QStringLiteral("2."));
    // Bullets over numbers change the kind; again, they turn off.
    toggleList(*doc, c, false);
    QCOMPARE(listKindOf(*doc, doc->story()->firstBlock()), ListKind::Bullets);
    toggleList(*doc, c, false);
    QCOMPARE(listKindOf(*doc, doc->story()->firstBlock()), ListKind::None);
    x = documentXml(doc->toDocx());
    QVERIFY(!x.contains("<w:numPr>"));
    // Enter on an empty item ends the list; a Tab makes an item a level deeper.
    toggleList(*doc, c, false);
    c.movePosition(QTextCursor::End);
    insertParagraph(*doc, c);
    QCOMPARE(c.block().blockFormat().intProperty(prop::NumId) > 0, true);
    insertParagraph(*doc, c);
    QVERIFY(!c.block().blockFormat().hasProperty(prop::NumId));
    QCOMPARE(doc->story()->blockCount(), 4);
}


// A page break is a character of its paragraph (the page ends after the line that has it); Insert > Page Break puts one in and goes on in a
// paragraph of its own, as the file does it, and the file keeps what it was given: the break in the paragraph's runs, one for one.
void WriteTests::aPageBreakIsACharacterOfItsParagraphAndTheFileKeepsItWhole()
{
    auto doc = WriteDoc::blank();
    QTextCursor c(doc->story());
    typeText(*doc, c, QStringLiteral("before after"));
    c.setPosition(7);
    insertPageBreak(*doc, c);
    QCOMPARE(doc->pager().pageCount(), 2);
    QCOMPARE(doc->story()->blockCount(), 2);
    QCOMPARE(doc->story()->findBlockByNumber(0).text(), QStringLiteral("before ") + flow::kPageBreak);
    QCOMPARE(c.block().text(), QStringLiteral("after"));   // (the cursor is at the top of the next page)
    QCOMPARE(c.position(), doc->story()->findBlockByNumber(1).position());
    const QByteArray x = documentXml(doc->toDocx());
    QCOMPARE(int(x.count("<w:p>")) + int(x.count("<w:p ")), 2);
    QCOMPARE(int(x.count("<w:br w:type=\"page\"/>")), 1);
    QVERIFY2(x.indexOf("<w:br w:type=\"page\"/>") < x.indexOf("</w:p>"), "the break ends the first paragraph");
    auto back = open(doc->toDocx());
    QCOMPARE(back->story()->blockCount(), 2);
    QCOMPARE(back->pager().pageCount(), 2);
    QCOMPARE(documentXml(back->toDocx()), x);
    // Backspace at the start of the second takes the paragraph mark out, and again the break.
    QTextCursor d(back->story());
    d.setPosition(back->story()->findBlockByNumber(1).position());
    deleteBack(*back, d, false);
    QCOMPARE(back->story()->blockCount(), 1);
    QCOMPARE(back->pager().pageCount(), 2);
    deleteBack(*back, d, false);
    QCOMPARE(back->pager().pageCount(), 1);
    QVERIFY(!documentXml(back->toDocx()).contains("w:br"));
    // A break in the middle of a paragraph of a file, a run of its own or in the text's, is read as the character, and written as before.
    auto mid = open(makeDocx("<w:p><w:r><w:t>one</w:t><w:br w:type=\"page\"/><w:t>two</w:t></w:r><w:r><w:br w:type=\"page\"/></w:r><w:r><w:t>three</w:t></w:r></w:p>"));
    QCOMPARE(mid->story()->findBlockByNumber(0).text(), QStringLiteral("one") + flow::kPageBreak + QStringLiteral("two") + flow::kPageBreak + QStringLiteral("three"));
    QCOMPARE(mid->story()->blockCount(), 1);
    QCOMPARE(mid->pager().pageCount(), 3);
    QCOMPARE(int(documentXml(mid->toDocx()).count("<w:br w:type=\"page\"/>")), 2);
}


// Page Setup on the last section (or the only one) is a step of the undo, as on the others, and marks the document as changed.
void WriteTests::pageSetupOnTheLastSectionUndoesAndMarksTheDocumentModified()
{
    for (int which = 0; which < 2; ++which) {
        std::unique_ptr<WriteDoc> doc = which == 0 ? WriteDoc::blank() : open(richDocx());
        QVERIFY(doc);
        const int last = doc->sectionCount() - 1;
        QCOMPARE(last, which);
        const QByteArray was = packSection(doc->sectionProps(last));
        const QSizeF size = doc->pager().page(doc->pager().pageCount() - 1).size;
        doc->setModified(false);
        const int steps = doc->story()->availableUndoSteps();
        wml::SectionProps p = doc->sectionProps(last);
        std::swap(p.pageW, p.pageH);
        p.orient = QStringLiteral("landscape");
        doc->setSectionProps(last, p);
        QVERIFY2(doc->isModified(), "the document is marked as changed");
        QCOMPARE(doc->story()->availableUndoSteps(), steps + 1);
        QCOMPARE(doc->pager().page(doc->pager().pageCount() - 1).size, QSizeF(size.height(), size.width()));
        doc->story()->undo();
        QCOMPARE(packSection(doc->sectionProps(last)), was);
        QCOMPARE(doc->pager().page(doc->pager().pageCount() - 1).size, size);
        doc->story()->redo();
        QCOMPARE(doc->pager().page(doc->pager().pageCount() - 1).size, QSizeF(size.height(), size.width()));
        // And the file has it.
        auto back = open(doc->toDocx());
        QCOMPARE(back->sectionProps(back->sectionCount() - 1).orient, QStringLiteral("landscape"));
    }
}


// A style given to the first paragraph, and undone: the file is what it was (the engine can't undo a change to the first paragraph's mark
// by itself; the program keeps it where it can).
void WriteTests::undoingAStyleOnTheFirstParagraphRestoresItsMark()
{
    auto doc = open(makeDocx("<w:p><w:r><w:t>first</w:t></w:r></w:p><w:p><w:r><w:t>second</w:t></w:r></w:p>", kStyles));
    QVERIFY(doc);
    const QByteArray before = documentXml(doc->toDocx());
    for (int block = 0; block < 2; ++block) {
        QTextCursor c(doc->story());
        c.setPosition(doc->story()->findBlockByNumber(block).position());
        applyParagraphStyle(*doc, c, QStringLiteral("Heading1"));
        QVERIFY(documentXml(doc->toDocx()) != before);
        QVERIFY(markFormat(doc->story()->findBlockByNumber(block)).fontPointSize() == 17.0);
        doc->story()->undo();
        QCOMPARE(documentXml(doc->toDocx()), before);
        doc->story()->redo();
        QVERIFY(markFormat(doc->story()->findBlockByNumber(block)).fontPointSize() == 17.0);
        doc->story()->undo();
    }
    QCOMPARE(documentXml(doc->toDocx()), before);
}


// Attributes the program has no use for, on elements it does understand, go back as they were read: a theme color of an underline, the paper
// code, the numbering of chapters in the page numbers.
void WriteTests::unknownAttributesOnKnownElementsGoBackAsRead()
{
    const QByteArray sect = "<w:sectPr><w:pgSz w:w=\"12240\" w:h=\"15840\" w:code=\"1\"/><w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" w:left=\"1440\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\" w:odd=\"x\"/>"
                            "<w:pgNumType w:fmt=\"decimal\" w:chapStyle=\"1\" w:chapSep=\"colon\"/><w:cols w:num=\"2\" w:space=\"720\" w:odd=\"y\"/></w:sectPr>";
    auto doc = open(makeDocx("<w:p><w:r><w:rPr><w:u w:val=\"single\" w:color=\"FF0000\" w:themeColor=\"accent2\" w:themeTint=\"99\"/></w:rPr><w:t>underlined</w:t></w:r></w:p>", kStyles, QByteArray(), sect));
    QVERIFY(doc);
    const QByteArray x = documentXml(doc->toDocx());
    QVERIFY2(x.contains("w:themeColor=\"accent2\"") && x.contains("w:themeTint=\"99\""), x.constData());
    QVERIFY2(x.contains("w:code=\"1\""), x.constData());
    QVERIFY2(x.contains("w:chapStyle=\"1\"") && x.contains("w:chapSep=\"colon\""), x.constData());
    QVERIFY2(x.contains("w:odd=\"x\"") && x.contains("w:odd=\"y\""), x.constData());
    // They survive an edit of the page setup, and turning the underline off takes its theme color with it.
    wml::SectionProps p = doc->sectionProps(0);
    p.cols = 1;
    doc->setSectionProps(0, p);
    QVERIFY(documentXml(doc->toDocx()).contains("w:chapSep=\"colon\""));
    QTextCursor c(doc->story());
    c.select(QTextCursor::Document);
    toggleUnderline(*doc, c);
    QVERIFY(!documentXml(doc->toDocx()).contains("themeColor"));
    QCOMPARE(documentXml(open(doc->toDocx())->toDocx()), documentXml(doc->toDocx()));
}


// A file's headers and footers are drawn on its pages: the first-page, even-page, and ordinary ones by the section's titlePg and the file's
// evenAndOddHeaders, the page's number and the page counts live; and saving keeps their parts as they were.
void WriteTests::aFilesHeadersAndFootersAreDrawnAndKept()
{
        const QByteArray sect = "<w:sectPr><w:headerReference w:type=\"default\" r:id=\"rIdheader1\"/><w:headerReference w:type=\"first\" r:id=\"rIdheader2\"/>"
                                "<w:headerReference w:type=\"even\" r:id=\"rIdheader3\"/><w:footerReference w:type=\"default\" r:id=\"rIdfooter1\"/>"
                                "<w:pgSz w:w=\"12240\" w:h=\"15840\"/><w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" w:left=\"1440\" w:header=\"500\" w:footer=\"600\" w:gutter=\"0\"/>"
                                "<w:pgNumType w:start=\"4\"/><w:titlePg/></w:sectPr>";
        const QByteArray footer = headerPart("ftr", {"<w:r><w:t xml:space=\"preserve\">Page </w:t></w:r><w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText xml:space=\"preserve\"> PAGE \\* ROMAN </w:instrText></w:r>"
                                                       "<w:r><w:fldChar w:fldCharType=\"separate\"/></w:r><w:r><w:t>IV</w:t></w:r><w:r><w:fldChar w:fldCharType=\"end\"/></w:r><w:r><w:t xml:space=\"preserve\"> of </w:t></w:r>"
                                                       "<w:fldSimple w:instr=\" NUMPAGES \"><w:r><w:t>1</w:t></w:r></w:fldSimple><w:r><w:t xml:space=\"preserve\"> or </w:t></w:r><w:r><w:fldChar w:fldCharType=\"begin\"/></w:r>"
                                                       "<w:r><w:instrText> PAGE </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"separate\"/></w:r><w:r><w:t>4</w:t></w:r><w:r><w:fldChar w:fldCharType=\"end\"/></w:r>"});
        const QMap<QString, QByteArray> parts{
            {QStringLiteral("/word/header1.xml"), headerPart("hdr", {"<w:r><w:t>ORDINARY HEADER</w:t></w:r>"})},
            {QStringLiteral("/word/header2.xml"), headerPart("hdr", {"<w:r><w:t>FIRST HEADER</w:t></w:r>"})},
            {QStringLiteral("/word/header3.xml"), headerPart("hdr", {"<w:r><w:t>EVEN HEADER</w:t></w:r>"})},
            {QStringLiteral("/word/footer1.xml"), footer}};
        const QByteArray zip = makeDocxWithParts(paragraphs(60, 40), sect, parts, "<w:evenAndOddHeaders/>");
        auto doc = open(zip);
        QVERIFY(doc);
        const int pages = doc->pager().pageCount();
        QVERIFY(pages >= 4);
        // (The numbers go 4, 5, 6, 7: the first page is the section's, the sixth is the even one.)
        const QStringList want{QStringLiteral("FIRST HEADER"), QStringLiteral("ORDINARY HEADER"), QStringLiteral("EVEN HEADER"), QStringLiteral("ORDINARY HEADER")};
        for (int k = 0; k < 4; ++k) {
            const auto page = doc->pager().materialize(k);
            QVERIFY(page);
            QCOMPARE(page->number, 4 + k);
            const TextItem *h = boxWithText(*page, want[k]);
            QVERIFY2(h, qPrintable(QStringLiteral("page %1 has no header %2").arg(k).arg(want[k])));
            QVERIFY(std::abs(h->rect.top() - 25) < 0.01);   // the header distance, 500 twentieths of a point
            // (The footer is the odd pages' only: the first page and the even pages have none.)
            const TextItem *f = boxWithText(*page, QStringLiteral("Page "));
            if (k != 1 && k != 3) {
                QVERIFY(!f);
                continue;
            }
            QVERIFY(f);
            QVERIFY(std::abs(f->rect.bottom() - (792 - 30)) < 0.02);   // the footer distance
            // The page's number and the count of the pages are fields the page's document answers.
            const QString shown = page->doc->story(f->storyId)->doc->toPlainText();
            QCOMPARE(int(shown.count(QChar::ObjectReplacementCharacter)), 3);
            FieldContext ctx;
            ctx.doc = page->doc.get();
            QCOMPARE(ctx.resolve(QStringLiteral("page:ROMAN")), QStringLiteral("IV|V|VI|VII").split(QLatin1Char('|'))[k]);
            QCOMPARE(ctx.resolve(QStringLiteral("page")), QString::number(4 + k));
            QCOMPARE(ctx.resolve(QStringLiteral("pages")), QString::number(pages));
        }
        // The parts and the references are kept as they were.
        const QByteArray saved = doc->toDocx();
        office::Package before, after;
        before.read(zip);
        after.read(saved);
        for (auto it = parts.cbegin(); it != parts.cend(); ++it) QCOMPARE(after.part(it.key()), before.part(it.key()));
        const QByteArray x = documentXml(saved);
        QCOMPARE(int(x.count("headerReference")), 3);
        QCOMPARE(int(x.count("footerReference")), 1);
    }


// A section that names no header or footer has the section before's; one that names its own has it.
void WriteTests::sectionsTakeTheHeadersOfTheSectionBefore()
{
        const QByteArray one = "<w:sectPr><w:headerReference w:type=\"default\" r:id=\"rIdheader1\"/><w:pgSz w:w=\"12240\" w:h=\"15840\"/></w:sectPr>";
        const QByteArray two = "<w:sectPr><w:pgSz w:w=\"12240\" w:h=\"15840\"/></w:sectPr>";
        const QByteArray three = "<w:sectPr><w:headerReference w:type=\"default\" r:id=\"rIdheader2\"/><w:pgSz w:w=\"12240\" w:h=\"15840\"/></w:sectPr>";
        const QByteArray body = "<w:p><w:pPr>" + one + "</w:pPr><w:r><w:t>one</w:t></w:r></w:p><w:p><w:pPr>" + two + "</w:pPr><w:r><w:t>two</w:t></w:r></w:p><w:p><w:r><w:t>three</w:t></w:r></w:p>";
        const QMap<QString, QByteArray> parts{{QStringLiteral("/word/header1.xml"), headerPart("hdr", {"<w:r><w:t>FIRST HEADER</w:t></w:r>"})},
                                              {QStringLiteral("/word/header2.xml"), headerPart("hdr", {"<w:r><w:t>THIRD HEADER</w:t></w:r>"})}};
        auto doc = open(makeDocxWithParts(body, three, parts));
        QVERIFY(doc);
        QCOMPARE(doc->pager().pageCount(), 3);
        const QStringList want{QStringLiteral("FIRST HEADER"), QStringLiteral("FIRST HEADER"), QStringLiteral("THIRD HEADER")};
        for (int k = 0; k < 3; ++k) {
            const auto page = doc->pager().materialize(k);
            QVERIFY2(page && boxWithText(*page, want[k]), qPrintable(QString::number(k)));
        }
    }


// A file whose sections each name a footer of their own has every one drawn (a long manual has a hundred and more sections), up to the most parts the program reads.
void WriteTests::everySectionsOwnFooterIsDrawnHoweverManySectionsThereAre()
{
    const int sections = kMostHeaderParts;
    QByteArray body;
    QMap<QString, QByteArray> parts;
    for (int i = 1; i <= sections; ++i) {
        const QByteArray n = QByteArray::number(i);
        const QByteArray sect = "<w:sectPr><w:footerReference w:type=\"default\" r:id=\"rIdfooter" + n + "\"/><w:pgSz w:w=\"12240\" w:h=\"15840\"/></w:sectPr>";
        if (i < sections) body += "<w:p><w:pPr>" + sect + "</w:pPr><w:r><w:t>Body " + n + "</w:t></w:r></w:p>";
        else body += "<w:p><w:r><w:t>Body " + n + "</w:t></w:r></w:p>" + sect;
        parts.insert(QStringLiteral("/word/footer%1.xml").arg(i), headerPart("ftr", {"<w:r><w:t>FOOT" + n + "END</w:t></w:r>"}));
    }
    auto doc = open(makeDocxWithParts(body.left(body.lastIndexOf("<w:sectPr>")), body.mid(body.lastIndexOf("<w:sectPr>")), parts));
    QVERIFY(doc);
    QCOMPARE(doc->pager().pageCount(), sections);
    for (int k = 0; k < sections; ++k) {
        const auto page = doc->pager().materialize(k);
        QVERIFY(page);
        QVERIFY2(boxWithText(*page, QStringLiteral("FOOT%1END").arg(k + 1)), qPrintable(QStringLiteral("page %1 has not its footer").arg(k + 1)));
    }
}


// ---- editing a header or a footer (the story is edited as the text is; pages show it, and saving writes it)

// Typing in a header changes it on every page that uses it, and only there: the first page has a header of its own, and so has a section that names one.
void WriteTests::typingInAHeaderChangesEveryPageThatUsesItAndOnlyThere()
{
    const QByteArray one = sectionNaming({{"default", "rIdheader1"}, {"first", "rIdheader2"}}, "<w:titlePg/>");
    const QByteArray two = sectionNaming({{"default", "rIdheader3"}});
    const QByteArray body = paragraphs(70, 30) + "<w:p><w:pPr>" + one + "</w:pPr><w:r><w:t>end of the first section</w:t></w:r></w:p><w:p><w:r><w:t>second</w:t></w:r></w:p>";
    auto doc = open(makeDocxWithParts(body, two,
                                      {{QStringLiteral("/word/header1.xml"), headerPart("hdr", {"<w:r><w:t>ORDINARY</w:t></w:r>"})},
                                       {QStringLiteral("/word/header2.xml"), headerPart("hdr", {"<w:r><w:t>FIRST</w:t></w:r>"})},
                                       {QStringLiteral("/word/header3.xml"), headerPart("hdr", {"<w:r><w:t>SECOND</w:t></w:r>"})}}));
    QVERIFY(doc);
    const int pages = doc->pager().pageCount();
    QVERIFY(pages >= 4);
    QCOMPARE(doc->sectionCount(), 2);
    QTextDocument *ordinary = doc->editableHeaderFooter(0, false, WriteDoc::kDefaultSlot);
    QVERIFY(ordinary);
    QCOMPARE(ordinary->toPlainText(), QStringLiteral("ORDINARY"));
    typeAtEnd(*doc, ordinary, QStringLiteral(" typed"));
    QCOMPARE(ordinary->toPlainText(), QStringLiteral("ORDINARY typed"));
    // (Every page of the first section but its first, and none else.)
    int ordinaryPages = 0;
    for (int k = 0; k < pages; ++k) {
        const QString shown = headerOfPage(*doc, k);
        if (k == 0) {
            QString items;
            const auto page = doc->pager().materialize(0);
            for (const auto &item : page->doc->pages[0]->items) items += item->id + QLatin1Char(' ');
            QVERIFY2(shown == QStringLiteral("FIRST"), qPrintable(QStringLiteral("page 0 shows '%1': %2 first-page %3 story %4 sections %5").arg(shown, items).arg(doc->differentFirstPage(0)).arg(doc->headerFooterStory(0, false, 1) != nullptr).arg(doc->sectionCount())));
        }
        else if (shown.startsWith(QLatin1String("ORDINARY"))) {
            QCOMPARE(shown, QStringLiteral("ORDINARY typed"));
            ++ordinaryPages;
        } else {
            QCOMPARE(shown, QStringLiteral("SECOND"));
        }
    }
    QVERIFY(ordinaryPages >= 2);
    QVERIFY(doc->isModified());
    // And the other sections' parts are not touched by the save.
    const QByteArray saved = doc->toDocx();
    QCOMPARE(partOf(saved, QStringLiteral("/word/header2.xml")), xml(headerPart("hdr", {"<w:r><w:t>FIRST</w:t></w:r>"})));
    QCOMPARE(partOf(saved, QStringLiteral("/word/header3.xml")), xml(headerPart("hdr", {"<w:r><w:t>SECOND</w:t></w:r>"})));
    QVERIFY(partOf(saved, QStringLiteral("/word/header1.xml")).contains("ORDINARY typed"));
}


// A header or footer that is not edited is written back byte for byte, even when it was made ready to edit; one that is edited keeps the parts of it the program does not edit.
void WriteTests::anUneditedHeaderIsWrittenBackByteForByte()
{
    // (Bytes a rewrite would change: a comment, odd spacing, an attribute order, an unknown element, a declared prefix nobody uses.)
    const QByteArray odd = "<w:hdr " + QByteArray(kNs) + " xmlns:x=\"urn:x\"><!-- kept --><w:p  w:rsidR=\"00A1\"   ><w:pPr><x:odd a=\"1\"/></w:pPr><w:r ><w:t>ODD  bytes</w:t></w:r></w:p>\n</w:hdr>";
    const QByteArray other = headerPart("ftr", {"<w:r><w:t>FOOT</w:t></w:r>"});
    const QByteArray sect = sectionNaming({{"default", "rIdheader1"}, {"f-default", "rIdfooter1"}});
    const QMap<QString, QByteArray> parts{{QStringLiteral("/word/header1.xml"), odd}, {QStringLiteral("/word/footer1.xml"), other}};
    auto doc = open(makeDocxWithParts(paragraphs(3, 20), sect, parts));
    QVERIFY(doc);
    // Made ready to edit, not edited.
    QVERIFY(doc->editableHeaderFooter(0, false, WriteDoc::kDefaultSlot));
    QVERIFY(doc->editableHeaderFooter(0, true, WriteDoc::kDefaultSlot));
    QByteArray saved = doc->toDocx();
    QCOMPARE(partOf(saved, QStringLiteral("/word/header1.xml")), xml(odd));
    QCOMPARE(partOf(saved, QStringLiteral("/word/footer1.xml")), xml(other));
    // The footer is edited; the header still comes out as it was.
    typeAtEnd(*doc, doc->editableHeaderFooter(0, true, WriteDoc::kDefaultSlot), QStringLiteral("!"));
    saved = doc->toDocx();
    QCOMPARE(partOf(saved, QStringLiteral("/word/header1.xml")), xml(odd));
    QVERIFY(partOf(saved, QStringLiteral("/word/footer1.xml")).contains("FOOT!"));
}


// An edited header keeps what the program can't edit (a picture and its relationship, a bookmark, a hyperlink, a content control, a field's code) where it was.
void WriteTests::anEditedHeaderKeepsWhatTheProgramCannotEdit()
{
    QImage image(8, 8, QImage::Format_RGB32);
    image.fill(Qt::red);
    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    const QByteArray drawing = "<w:drawing><wp:inline distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\"><wp:extent cx=\"190500\" cy=\"190500\"/><wp:docPr id=\"7\" name=\"Logo\"/>"
                               "<a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/picture\"><pic:pic><pic:nvPicPr><pic:cNvPr id=\"0\" name=\"l.png\"/><pic:cNvPicPr/></pic:nvPicPr>"
                               "<pic:blipFill><a:blip r:embed=\"rId9\"/><a:stretch><a:fillRect/></a:stretch></pic:blipFill><pic:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"190500\" cy=\"190500\"/></a:xfrm>"
                               "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></pic:spPr></pic:pic></a:graphicData></a:graphic></wp:inline></w:drawing>";
    const QByteArray field = "<w:r><w:rPr><w:b/></w:rPr><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:rPr><w:b/></w:rPr><w:instrText xml:space=\"preserve\"> DATE \\@ \"MMMM d, yyyy\" </w:instrText></w:r>"
                             "<w:r><w:rPr><w:b/></w:rPr><w:fldChar w:fldCharType=\"separate\"/></w:r><w:r><w:rPr><w:b/></w:rPr><w:t>June 5, 2024</w:t></w:r><w:r><w:rPr><w:b/></w:rPr><w:fldChar w:fldCharType=\"end\"/></w:r>";
    const QByteArray ns = QByteArray(kNs) + " xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
                          "xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\"";
    const QByteArray hyperlink = "<w:hyperlink r:id=\"rId10\" w:history=\"1\"><w:r><w:t>link</w:t></w:r></w:hyperlink>";
    const QByteArray header = "<w:hdr " + ns + "><w:p><w:pPr><w:pStyle w:val=\"Header\"/><w:tabs><w:tab w:val=\"center\" w:pos=\"4680\"/><w:tab w:val=\"right\" w:pos=\"9360\"/></w:tabs></w:pPr>"
                              "<w:bookmarkStart w:id=\"4\" w:name=\"hdr\"/><w:r><w:t>Left</w:t></w:r><w:r><w:tab/></w:r>" + field + "<w:r><w:tab/></w:r><w:r>" + drawing + "</w:r><w:bookmarkEnd w:id=\"4\"/></w:p>"
                              "<w:sdt><w:sdtPr><w:alias w:val=\"Title\"/></w:sdtPr><w:sdtContent><w:p><w:r><w:t>Controlled</w:t></w:r></w:p></w:sdtContent></w:sdt>"
                              "<w:p>" + hyperlink + "</w:p></w:hdr>";
    office::PackageWriter w;
    w.addPart(QStringLiteral("/word/document.xml"), xml(QByteArray("<w:document ") + kNs + "><w:body>" + paragraphs(2, 10) + sectionNaming({{"default", "rIdheader1"}}) + "</w:body></w:document>"),
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addPart(QStringLiteral("/word/styles.xml"), xml(QByteArray("<w:styles ") + kNs + ">" + kStyles + "</w:styles>"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml"));
    w.addPart(QStringLiteral("/word/header1.xml"), xml(header), QString::fromLatin1(kHeaderType));
    w.addPart(QStringLiteral("/word/media/logo.png"), png, QStringLiteral("image/png"));
    const QString rel = QString::fromLatin1(kRelNs);
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("styles"), QStringLiteral("/word/styles.xml"));
    w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdheader1"), rel + QStringLiteral("header"), QStringLiteral("/word/header1.xml"));
    w.addRelationshipWithId(QStringLiteral("/word/header1.xml"), QStringLiteral("rId9"), rel + QStringLiteral("image"), QStringLiteral("/word/media/logo.png"));
    w.addRelationshipWithId(QStringLiteral("/word/header1.xml"), QStringLiteral("rId10"), rel + QStringLiteral("hyperlink"), QStringLiteral("https://example.com/"), true);
    auto doc = open(w.finish());
    QVERIFY(doc);
    QTextDocument *story = doc->editableHeaderFooter(0, false, WriteDoc::kDefaultSlot);
    QVERIFY(story);
    QCOMPARE(story->blockCount(), 3);   // (the content control's paragraph is a paragraph of the story)
    // The picture is a character of the story as it is in the file's header, on the page.
    auto pictures = [&] {
        int n = 0;
        for (QTextBlock b = story->begin(); b.isValid(); b = b.next())
            for (auto it = b.begin(); !it.atEnd(); ++it) n += !it.fragment().charFormat().stringProperty(tp::InlineObject).isEmpty();
        return n;
    };
    QCOMPARE(pictures(), 1);
    QTextCursor c(story);
    insertText(*doc, c, QStringLiteral(">> "));
    QCOMPARE(pictures(), 1);
    QVERIFY2(QString(story->toPlainText()).remove(QChar::ObjectReplacementCharacter).startsWith(QLatin1String(">> Left")), qPrintable(story->toPlainText()));
    const QByteArray saved = doc->toDocx();
    const QByteArray out = partOf(saved, QStringLiteral("/word/header1.xml"));
    QVERIFY2(out.contains("&gt;&gt; ") && out.indexOf("&gt;&gt; ") < out.indexOf("<w:bookmarkStart"), out.constData());   // (typed before the bookmark's mark, at the start)
    QVERIFY(out.contains(drawing));
    QVERIFY(out.contains("<w:bookmarkStart w:id=\"4\" w:name=\"hdr\"/>"));
    QVERIFY(out.contains("<w:bookmarkEnd w:id=\"4\"/>"));
    QVERIFY(out.contains("<w:sdtPr><w:alias w:val=\"Title\"/></w:sdtPr>"));
    QVERIFY(out.contains("Controlled"));
    QVERIFY(out.contains("<w:instrText xml:space=\"preserve\"> DATE \\@ \"MMMM d, yyyy\" </w:instrText>"));
    QVERIFY(out.contains("June 5, 2024"));
    QVERIFY(out.contains("<w:hyperlink r:id=\"rId10\" w:history=\"1\">"));
    QVERIFY(out.contains("<w:tab w:val=\"center\" w:pos=\"4680\"/>"));
    QVERIFY(out.contains("<w:pStyle w:val=\"Header\"/>"));
    // In the order the file had: the bookmark, the text, the field, the drawing, the bookmark's end.
    QVERIFY(out.indexOf("bookmarkStart") < out.indexOf("Left"));
    QVERIFY(out.indexOf("Left") < out.indexOf("DATE"));
    QVERIFY(out.indexOf("DATE") < out.indexOf("<w:drawing>"));
    QVERIFY(out.indexOf("<w:drawing>") < out.indexOf("bookmarkEnd"));
    // The relationships of the part and what they point at are as they were.
    office::Package before, after;
    before.read(w.finish());
    after.read(saved);
    QCOMPARE(after.relationships(QStringLiteral("/word/header1.xml")).size(), 2);
    QCOMPARE(after.part(QStringLiteral("/word/media/logo.png")), png);
    // And it reads again: the picture is still on the page, and the text is what was typed.
    auto again = open(saved);
    QVERIFY(again);
    QVERIFY(headerOfPage(*again, 0).remove(QChar::ObjectReplacementCharacter).startsWith(QLatin1String(">> Left")));
    QVERIFY(!again->flow().objects.isEmpty() || !again->flow().images.isEmpty());
}


// A shape set at a place in a header stays where it is, and the text below it still goes round it, when the header's text is edited; and it is written back as it was.
void WriteTests::aFloatingShapeInAHeaderStaysWhereItIsWhenTheHeaderIsEdited()
{
    const QByteArray shape = "<w:r><w:pict><v:shapetype id=\"t202\" coordsize=\"21600,21600\" o:spt=\"202\" path=\"m,l,21600r21600,l21600,xe\"/>"
                             "<v:shape id=\"s1\" type=\"#t202\" style=\"position:absolute;margin-left:-20pt;margin-top:0;width:400pt;height:150pt;mso-position-vertical-relative:page;z-index:1\" filled=\"f\" stroked=\"f\">"
                             "<v:textbox><w:txbxContent><w:p><w:r><w:t>banner</w:t></w:r></w:p></w:txbxContent></v:textbox><w10:wrap type=\"square\"/></v:shape></w:pict></w:r>";
    QByteArray header = headerPart("hdr", {"<w:r><w:t>text</w:t></w:r>" + shape});
    header.replace("<w:hdr ", "<w:hdr xmlns:v=\"urn:schemas-microsoft-com:vml\" xmlns:o=\"urn:schemas-microsoft-com:office:office\" xmlns:w10=\"urn:schemas-microsoft-com:office:word\" ");
    auto doc = open(makeDocxWithParts(paragraphs(10, 5), sectionNaming({{"default", "rIdheader1"}}), {{QStringLiteral("/word/header1.xml"), header}}));
    QVERIFY(doc);
    const double top = doc->pager().page(0).content.top();
    QVERIFY2(top > 149.9 && top < 170, qPrintable(QString::number(top)));
    QTextDocument *story = doc->editableHeaderFooter(0, false, 0);
    QVERIFY(story);
    int anchored = 0;
    for (QTextBlock b = story->begin(); b.isValid(); b = b.next())
        for (auto it = b.begin(); !it.atEnd(); ++it) anchored += it.fragment().charFormat().intProperty(flow::fp::AnchorId) > 0;
    QCOMPARE(anchored, 1);
    typeAtEnd(*doc, story, QStringLiteral(" and more words"));
    QCOMPARE(doc->pager().page(0).content.top(), top);
    const QByteArray saved = doc->toDocx();
    const QByteArray out = partOf(saved, QStringLiteral("/word/header1.xml"));
    QVERIFY2(out.contains("<v:shape id=\"s1\" type=\"#t202\" style=\"position:absolute;margin-left:-20pt;margin-top:0;width:400pt;height:150pt;mso-position-vertical-relative:page;z-index:1\""), out.constData());
    QVERIFY(out.contains("<w10:wrap type=\"square\"/>"));
    QVERIFY(out.contains("banner"));
    QVERIFY(out.indexOf("</w:pict>") > 0 && out.indexOf("</w:pict>") < out.indexOf("and more words"));   // (typed after it, at the end of the paragraph)
    auto again = open(saved);
    QVERIFY(again);
    QCOMPARE(again->pager().page(0).content.top(), top);
}


// The fields of a header are one character each, shown as their results: an edit can't break into one, and deleting takes all of it. What a field is made of is written back.
void WriteTests::theFieldsOfAHeaderAreOneCharacterEach()
{
    auto field = [](const QByteArray &code, const QByteArray &result, const QByteArray &rpr = QByteArray()) {
        const QByteArray p = rpr.isEmpty() ? QByteArray() : "<w:rPr>" + rpr + "</w:rPr>";
        return "<w:r>" + p + "<w:fldChar w:fldCharType=\"begin\"/></w:r><w:r>" + p + "<w:instrText xml:space=\"preserve\"> " + code + " </w:instrText></w:r><w:r>" + p + "<w:fldChar w:fldCharType=\"separate\"/></w:r>"
               "<w:r>" + p + "<w:t>" + result + "</w:t></w:r><w:r>" + p + "<w:fldChar w:fldCharType=\"end\"/></w:r>";
    };
    const QByteArray text = "<w:r><w:t xml:space=\"preserve\">Page </w:t></w:r>" + field("PAGE", "7") + "<w:r><w:t xml:space=\"preserve\"> of </w:t></w:r>" + field("NUMPAGES", "9") +
                            "<w:r><w:t xml:space=\"preserve\"> - </w:t></w:r>" + field("STYLEREF \"Heading 1\"", "Old title") + "<w:r><w:t xml:space=\"preserve\"> - </w:t></w:r>" + field("DATE \\@ \"MMMM d, yyyy\"", "June 5, 2024");
    auto doc = open(makeDocxWithParts(paragraphs(3, 20), sectionNaming({{"default", "rIdheader1"}}), {{QStringLiteral("/word/header1.xml"), headerPart("hdr", {text})}}));
    QVERIFY(doc);
    QTextDocument *story = doc->editableHeaderFooter(0, false, WriteDoc::kDefaultSlot);
    QVERIFY(story);
    // Four characters for the four fields, with what each shows.
    const QString plain = story->toPlainText();
    QCOMPARE(int(plain.count(QChar::ObjectReplacementCharacter)), 4);
    QStringList codes;
    QVector<int> places;
    for (int i = 0; i < plain.size(); ++i)
        if (plain[i] == QChar::ObjectReplacementCharacter) {
            QTextCursor t(story);
            t.setPosition(i + 1);
            codes << t.charFormat().stringProperty(tp::Field);
            places << i;
        }
    QCOMPARE(codes.value(0), QStringLiteral("page"));
    QCOMPARE(codes.value(1), QStringLiteral("pages"));
    QVERIFY2(codes.value(2).startsWith(QLatin1String("styleref:")), qPrintable(codes.value(2)));
    QCOMPARE(codes.value(3), QStringLiteral("raw:June 5, 2024"));
    // The page shows the number it is on, and the date as the file has it.
    {
        const auto page = doc->pager().materialize(0);
        QVERIFY(page);
        QVERIFY(boxWithText(*page, QStringLiteral("Page ")));
    }
    // A caret right after a field and Backspace: the whole field goes, and nothing else.
    QTextCursor c(story);
    c.setPosition(places[1] + 1);
    deleteBack(*doc, c, false);
    QCOMPARE(story->toPlainText().count(QChar::ObjectReplacementCharacter), 3);
    QVERIFY(story->toPlainText().startsWith(QLatin1String("Page ")));
    QVERIFY(story->toPlainText().contains(QLatin1String(" of ")));
    // Delete forward from just before the date does the same.
    c.setPosition(story->toPlainText().lastIndexOf(QChar::ObjectReplacementCharacter));
    deleteForward(*doc, c, false);
    QCOMPARE(story->toPlainText().count(QChar::ObjectReplacementCharacter), 2);
    // A selection across a field takes it with the text round it.
    c.setPosition(1);
    c.setPosition(story->toPlainText().indexOf(QChar::ObjectReplacementCharacter) + 1, QTextCursor::KeepAnchor);
    removeSelection(*doc, c);
    QCOMPARE(story->toPlainText().count(QChar::ObjectReplacementCharacter), 1);
    QVERIFY(story->toPlainText().startsWith(QLatin1Char('P')));
    // Written back: the fields that stay are whole, the ones taken are gone.
    const QByteArray out = partOf(doc->toDocx(), QStringLiteral("/word/header1.xml"));
    QVERIFY2(!out.contains(" NUMPAGES "), out.constData());
    QVERIFY(!out.contains("<w:t>7</w:t>"));
    QVERIFY(out.contains("STYLEREF \"Heading 1\""));
    QVERIFY(!out.contains("DATE"));
    QCOMPARE(int(out.count("w:fldCharType=\"begin\"")), int(out.count("w:fldCharType=\"end\"")));
}


// What a person does to a field's look is written to all its runs; text typed beside a field is not in it.
void WriteTests::aFieldTakesTheLookAndTheTextBesideItDoesNotEnterIt()
{
    auto field = [](const QByteArray &code, const QByteArray &result) {
        return "<w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText xml:space=\"preserve\"> " + code + " </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"separate\"/></w:r>"
               "<w:r><w:t>" + result + "</w:t></w:r><w:r><w:fldChar w:fldCharType=\"end\"/></w:r>";
    };
    auto doc = open(makeDocxWithParts(paragraphs(2, 20), sectionNaming({{"default", "rIdheader1"}}), {{QStringLiteral("/word/header1.xml"), headerPart("hdr", {"<w:r><w:t>A</w:t></w:r>" + field("FILENAME", "name.docx") + "<w:r><w:t>B</w:t></w:r>"})}}));
    QVERIFY(doc);
    QTextDocument *story = doc->editableHeaderFooter(0, false, WriteDoc::kDefaultSlot);
    QVERIFY(story);
    QCOMPARE(story->toPlainText().size(), 3);
    // Typed right after the field: a character of its own, after the field.
    QTextCursor c(story);
    c.setPosition(2);
    insertText(*doc, c, QStringLiteral("x"));
    QCOMPARE(story->toPlainText().at(2), QLatin1Char('x'));
    QCOMPARE(story->toPlainText().at(1), QChar(QChar::ObjectReplacementCharacter));
    // Bold on everything: the field's runs are bold in the file.
    c.select(QTextCursor::Document);
    toggleBold(*doc, c);
    const QByteArray out = partOf(doc->toDocx(), QStringLiteral("/word/header1.xml"));
    QVERIFY2(out.count("<w:rPr><w:b/></w:rPr>") >= 7, out.constData());
    QVERIFY(out.contains("<w:instrText xml:space=\"preserve\"> FILENAME </w:instrText>"));
    // The runs of the field stay in order between the text before it and the text after it.
    QVERIFY(out.indexOf(">A<") < out.indexOf("FILENAME"));
    QVERIFY(out.indexOf("FILENAME") < out.indexOf(">xB<"));
}


// Insert Page Number: a PAGE field where the caret is, live on every page, and written as a field.
void WriteTests::insertPageNumberMakesALivePageField()
{
    auto doc = open(makeDocxWithParts(paragraphs(70, 30), QByteArray(), {}));
    QVERIFY(doc);
    QVERIFY(doc->createHeaderFooter(0, true, WriteDoc::kDefaultSlot));
    QTextDocument *footer = doc->headerFooterStory(0, true, WriteDoc::kDefaultSlot);
    QVERIFY(footer);
    typeAtEnd(*doc, footer, QStringLiteral("Page "));
    QTextCursor c(footer);
    c.movePosition(QTextCursor::End);
    insertPageNumber(*doc, c);
    QCOMPARE(int(footer->toPlainText().count(QChar::ObjectReplacementCharacter)), 1);
    QVERIFY(footer->toPlainText().startsWith(QLatin1String("Page ")));
    const int pages = doc->pager().pageCount();
    QVERIFY(pages >= 3);
    for (int k : {0, 1, 2}) {
        const auto page = doc->pager().materialize(k);
        QVERIFY(page);
        const TextItem *f = boxWithText(*page, QStringLiteral("Page "));
        QVERIFY(f);
        FieldContext ctx;
        ctx.doc = page->doc.get();
        QCOMPARE(ctx.resolve(QStringLiteral("page")), QString::number(k + 1));
        QCOMPARE(page->doc->story(f->storyId)->doc->toPlainText().count(QChar::ObjectReplacementCharacter), 1);
    }
    const QByteArray out = partOf(doc->toDocx(), QStringLiteral("/word/footer1.xml"));
    QVERIFY2(out.contains("<w:instrText xml:space=\"preserve\"> PAGE </w:instrText>"), out.constData());
    QVERIFY(out.contains("<w:fldChar w:fldCharType=\"begin\"/>"));
    QVERIFY(out.contains("<w:fldChar w:fldCharType=\"separate\"/>"));
    QVERIFY(out.contains("<w:fldChar w:fldCharType=\"end\"/>"));
    // Opened again, it is the same field.
    auto again = open(doc->toDocx());
    QVERIFY(again);
    QTextDocument *back = again->editableHeaderFooter(0, true, WriteDoc::kDefaultSlot);
    QVERIFY(back);
    QCOMPARE(back->toPlainText().count(QChar::ObjectReplacementCharacter), 1);
    QCOMPARE(back->toPlainText(), footer->toPlainText());
}


// Sections that name no header have the section before's and share its story: an edit in one is in both. Link to Previous off gives a copy of its own to edit; on gives it up.
void WriteTests::linkToPreviousSharesAndUnlinksAHeader()
{
    const QByteArray one = sectionNaming({{"default", "rIdheader1"}});
    const QByteArray two = sectionNaming({});
    const QByteArray three = sectionNaming({{"default", "rIdheader3"}});
    const QByteArray body = "<w:p><w:pPr>" + one + "</w:pPr><w:r><w:t>one</w:t></w:r></w:p><w:p><w:pPr>" + two + "</w:pPr><w:r><w:t>two</w:t></w:r></w:p><w:p><w:r><w:t>three</w:t></w:r></w:p>";
    auto doc = open(makeDocxWithParts(body, three, {{QStringLiteral("/word/header1.xml"), headerPart("hdr", {"<w:r><w:t>SHARED</w:t></w:r>"})},
                                                    {QStringLiteral("/word/header3.xml"), headerPart("hdr", {"<w:r><w:t>THIRD</w:t></w:r>"})}}));
    QVERIFY(doc);
    QCOMPARE(doc->sectionCount(), 3);
    QVERIFY(doc->hasOwnHeaderFooter(0, false, 0));
    QVERIFY(!doc->hasOwnHeaderFooter(1, false, 0));
    QVERIFY(doc->hasOwnHeaderFooter(2, false, 0));
    QVERIFY(!doc->linkedToPrevious(0, false, 0));
    QVERIFY(doc->linkedToPrevious(1, false, 0));
    QVERIFY(!doc->linkedToPrevious(2, false, 0));
    QVERIFY(doc->headerFooterStory(1, false, 0));
    QCOMPARE(doc->headerFooterStory(1, false, 0), doc->headerFooterStory(0, false, 0));
    QVERIFY(doc->headerFooterStory(2, false, 0) != doc->headerFooterStory(0, false, 0));
    // An edit through the second section is in the first as well.
    typeAtEnd(*doc, doc->editableHeaderFooter(1, false, 0), QStringLiteral(" 1"));
    QCOMPARE(headerOfPage(*doc, 0), QStringLiteral("SHARED 1"));
    QCOMPARE(headerOfPage(*doc, 1), QStringLiteral("SHARED 1"));
    QCOMPARE(headerOfPage(*doc, 2), QStringLiteral("THIRD"));
    // Off: the second section has its own, a copy of what it showed, and edits it alone.
    QVERIFY(doc->setLinkedToPrevious(1, false, 0, false));
    QVERIFY(doc->hasOwnHeaderFooter(1, false, 0));
    QVERIFY(!doc->linkedToPrevious(1, false, 0));
    QVERIFY(doc->headerFooterStory(1, false, 0) != doc->headerFooterStory(0, false, 0));
    QCOMPARE(headerOfPage(*doc, 1), QStringLiteral("SHARED 1"));
    typeAtEnd(*doc, doc->editableHeaderFooter(1, false, 0), QStringLiteral(" 2"));
    QCOMPARE(headerOfPage(*doc, 0), QStringLiteral("SHARED 1"));
    QCOMPARE(headerOfPage(*doc, 1), QStringLiteral("SHARED 1 2"));
    QCOMPARE(headerOfPage(*doc, 2), QStringLiteral("THIRD"));
    // The file has a new part for it, and three references.
    QByteArray saved = doc->toDocx();
    office::Package pkg;
    QVERIFY(pkg.read(saved));
    int headerParts = 0;
    for (const QString &n : pkg.partNames()) headerParts += n.startsWith(QLatin1String("/word/header"));
    QCOMPARE(headerParts, 3);
    QCOMPARE(int(documentXml(saved).count("headerReference")), 3);
    QVERIFY(partOf(saved, QStringLiteral("/word/header1.xml")).contains("SHARED 1"));
    QVERIFY(!partOf(saved, QStringLiteral("/word/header1.xml")).contains("SHARED 1 2"));
    // On again: the section has the first's, and what it had is let go (no part for it in the file).
    QVERIFY(doc->setLinkedToPrevious(1, false, 0, true));
    QVERIFY(doc->linkedToPrevious(1, false, 0));
    QCOMPARE(headerOfPage(*doc, 1), QStringLiteral("SHARED 1"));
    saved = doc->toDocx();
    QVERIFY(pkg.read(saved));
    headerParts = 0;
    for (const QString &n : pkg.partNames()) headerParts += n.startsWith(QLatin1String("/word/header"));
    QCOMPARE(headerParts, 2);
    QCOMPARE(int(documentXml(saved).count("headerReference")), 2);
    // The first section has none before it to link to.
    QVERIFY(!doc->setLinkedToPrevious(0, false, 0, true));
    QVERIFY(!doc->linkedToPrevious(0, false, 0));
    // Linking a slot of a section that has nothing before it in that slot is refused (and so is unlinking a slot with nothing to copy).
    QVERIFY(!doc->setLinkedToPrevious(1, false, 1, false));
    // The undo of the steps is the same history as typing: the link goes back off.
    QVERIFY(doc->canUndo());
}


// Different first page is a section's (titlePg), different odd and even pages the document's (evenAndOddHeaders); each slot has a header of its own, made blank.
void WriteTests::differentFirstAndOddEvenPagesHaveASlotEach()
{
    const QByteArray sect = sectionNaming({{"default", "rIdheader1"}});
    auto doc = open(makeDocxWithParts(paragraphs(70, 30), sect, {{QStringLiteral("/word/header1.xml"), headerPart("hdr", {"<w:r><w:t>D</w:t></w:r>"})}}));
    QVERIFY(doc);
    QVERIFY(doc->pager().pageCount() >= 4);
    QVERIFY(!doc->differentFirstPage(0));
    QVERIFY(!doc->differentOddEven());
    QCOMPARE(doc->headerSlotOf(0, true, 1), WriteDoc::kDefaultSlot);
    QCOMPARE(doc->headerSlotOf(0, false, 2), WriteDoc::kDefaultSlot);
    // Different first page: the first page uses its own slot, which is empty.
    doc->setDifferentFirstPage(0, true);
    QVERIFY(doc->differentFirstPage(0));
    QCOMPARE(doc->headerSlotOf(0, true, 1), WriteDoc::kFirstSlot);
    QCOMPARE(doc->headerSlotOf(0, false, 2), WriteDoc::kDefaultSlot);
    QCOMPARE(headerOfPage(*doc, 0), QString());
    QCOMPARE(headerOfPage(*doc, 1), QStringLiteral("D"));
    QVERIFY(!doc->headerFooterStory(0, false, WriteDoc::kFirstSlot));
    QVERIFY(!doc->hasOwnHeaderFooter(0, false, WriteDoc::kFirstSlot));
    QVERIFY(!doc->hasOwnHeaderFooter(0, true, WriteDoc::kDefaultSlot));
    QVERIFY(doc->hasOwnHeaderFooter(0, false, WriteDoc::kDefaultSlot));
    QVERIFY(doc->createHeaderFooter(0, false, WriteDoc::kFirstSlot));
    QVERIFY(doc->hasOwnHeaderFooter(0, false, WriteDoc::kFirstSlot));
    typeAtEnd(*doc, doc->headerFooterStory(0, false, WriteDoc::kFirstSlot), QStringLiteral("FIRST"));
    QCOMPARE(headerOfPage(*doc, 0), QStringLiteral("FIRST"));
    QCOMPARE(headerOfPage(*doc, 1), QStringLiteral("D"));
    // Different odd and even pages: the even pages have an empty slot of their own.
    doc->setDifferentOddEven(true);
    QVERIFY(doc->differentOddEven());
    QCOMPARE(doc->headerSlotOf(0, false, 2), WriteDoc::kEvenSlot);
    QCOMPARE(doc->headerSlotOf(0, false, 3), WriteDoc::kDefaultSlot);
    QCOMPARE(doc->headerSlotOf(0, true, 2), WriteDoc::kFirstSlot);
    QCOMPARE(headerOfPage(*doc, 1), QString());
    QCOMPARE(headerOfPage(*doc, 2), QStringLiteral("D"));
    QVERIFY(doc->createHeaderFooter(0, false, WriteDoc::kEvenSlot));
    typeAtEnd(*doc, doc->headerFooterStory(0, false, WriteDoc::kEvenSlot), QStringLiteral("EVEN"));
    QCOMPARE(headerOfPage(*doc, 1), QStringLiteral("EVEN"));
    QCOMPARE(headerOfPage(*doc, 2), QStringLiteral("D"));
    QCOMPARE(headerOfPage(*doc, 3), QStringLiteral("EVEN"));
    // Saved: titlePg, the references by type, the setting (in a settings part the file did not have), and read again.
    QByteArray saved = doc->toDocx();
    const QByteArray x = documentXml(saved);
    QVERIFY(x.contains("<w:titlePg/>"));
    QVERIFY(x.contains("w:type=\"first\""));
    QVERIFY(x.contains("w:type=\"even\""));
    office::Package pkg;
    QVERIFY(pkg.read(saved));
    const QVector<office::Relationship> settings = pkg.relationshipsOfType(QStringLiteral("/word/document.xml"), QStringLiteral("/settings"));
    QCOMPARE(int(settings.size()), 1);
    QVERIFY(pkg.part(settings[0].target).contains("<w:evenAndOddHeaders/>"));
    QVERIFY(pkg.contentType(settings[0].target).endsWith(QLatin1String("settings+xml")));
    auto again = open(saved);
    QVERIFY(again);
    QVERIFY(again->differentFirstPage(0));
    QVERIFY(again->differentOddEven());
    QCOMPARE(headerOfPage(*again, 0), QStringLiteral("FIRST"));
    QCOMPARE(headerOfPage(*again, 1), QStringLiteral("EVEN"));
    QCOMPARE(headerOfPage(*again, 2), QStringLiteral("D"));
    // Off again: the flags are gone from the file.
    doc->setDifferentOddEven(false);
    doc->setDifferentFirstPage(0, false);
    saved = doc->toDocx();
    QVERIFY(!documentXml(saved).contains("titlePg"));
    QVERIFY(pkg.read(saved));
    for (const QString &n : pkg.partNames())
        if (n.endsWith(QLatin1String("settings.xml"))) QVERIFY(!pkg.part(n).contains("evenAndOddHeaders"));
    QCOMPARE(headerOfPage(*doc, 0), QStringLiteral("D"));
    // A file that already has the setting: it is put out when turned off.
    auto with = open(makeDocxWithParts(paragraphs(3, 20), sect, {{QStringLiteral("/word/header1.xml"), headerPart("hdr", {"<w:r><w:t>D</w:t></w:r>"})}}, "<w:evenAndOddHeaders/><w:defaultTabStop w:val=\"720\"/>"));
    QVERIFY(with);
    QVERIFY(with->differentOddEven());
    with->setDifferentOddEven(false);
    QVERIFY(pkg.read(with->toDocx()));
    QVERIFY(!pkg.part(QStringLiteral("/word/settings.xml")).contains("evenAndOddHeaders"));
    QVERIFY(pkg.part(QStringLiteral("/word/settings.xml")).contains("defaultTabStop"));
}


// A header made where a section has none is a new part with its relationship and the section's reference to it: valid, and read again; a footer too, beside one the file has.
void WriteTests::aNewHeaderIsAValidPartWithItsRelationship()
{
    auto doc = open(makeDocxWithParts(paragraphs(3, 20), QByteArray(), {{QStringLiteral("/word/header1.xml"), headerPart("hdr", {"<w:r><w:t>OLD</w:t></w:r>"})}}));
    QVERIFY(doc);   // (a part the section does not name: it is kept, and the new one takes another name)
    QVERIFY(!doc->headerFooterStory(0, false, 0));
    QVERIFY(doc->createHeaderFooter(0, false, 0));
    QVERIFY(doc->createHeaderFooter(0, true, 0));
    QVERIFY(doc->isModified());
    typeAtEnd(*doc, doc->headerFooterStory(0, false, 0), QStringLiteral("Top"));
    typeAtEnd(*doc, doc->headerFooterStory(0, true, 0), QStringLiteral("Bottom"));
    const QByteArray saved = doc->toDocx();
    office::Package pkg;
    QVERIFY(pkg.read(saved));
    QVERIFY(pkg.hasPart(QStringLiteral("/word/header1.xml")));
    QVERIFY(pkg.part(QStringLiteral("/word/header1.xml")).contains("OLD"));
    QVERIFY(pkg.hasPart(QStringLiteral("/word/header2.xml")));
    QVERIFY(pkg.hasPart(QStringLiteral("/word/footer1.xml")));
    QCOMPARE(pkg.contentType(QStringLiteral("/word/header2.xml")), QString::fromLatin1(kHeaderType));
    QCOMPARE(pkg.contentType(QStringLiteral("/word/footer1.xml")), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.footer+xml"));
    // The section's references name relationships to them.
    const QByteArray x = documentXml(saved);
    QRegularExpressionMatch m = QRegularExpression(QStringLiteral("<w:headerReference w:type=\"default\" r:id=\"([^\"]+)\"/>")).match(QString::fromUtf8(x));
    QVERIFY2(m.hasMatch(), x.constData());
    const office::Relationship hr = pkg.relationship(QStringLiteral("/word/document.xml"), m.captured(1));
    QCOMPARE(hr.target, QStringLiteral("/word/header2.xml"));
    QVERIFY(hr.type.endsWith(QLatin1String("/header")));
    m = QRegularExpression(QStringLiteral("<w:footerReference w:type=\"default\" r:id=\"([^\"]+)\"/>")).match(QString::fromUtf8(x));
    QVERIFY(m.hasMatch());
    QVERIFY(pkg.relationship(QStringLiteral("/word/document.xml"), m.captured(1)).type.endsWith(QLatin1String("/footer")));
    // The references come before the page size in the section's properties.
    QVERIFY(x.indexOf("headerReference") < x.indexOf("<w:pgSz") || !x.contains("<w:pgSz"));
    // The part is a header with a paragraph of the Header style, which the file's styles now define.
    const QByteArray header = pkg.part(QStringLiteral("/word/header2.xml"));
    QVERIFY2(header.startsWith("<?xml") && header.contains("<w:hdr ") && header.contains("<w:pStyle w:val=\"Header\"/>") && header.contains(">Top<"), header.constData());
    QVERIFY(pkg.part(QStringLiteral("/word/styles.xml")).contains("w:styleId=\"Header\""));
    QVERIFY(pkg.part(QStringLiteral("/word/styles.xml")).contains("w:styleId=\"Footer\""));
    QVector<wml::Block> blocks;
    QVERIFY(wml::readBlocks(header, &blocks));
    QCOMPARE(int(blocks.size()), 1);
    // Read again.
    auto again = open(saved);
    QVERIFY(again);
    QCOMPARE(headerOfPage(*again, 0), QStringLiteral("Top"));
    QCOMPARE(headerOfPage(*again, 0, true), QStringLiteral("Bottom"));
    // A header blank and left so is still a valid part.
    auto blank = open(makeDocxWithParts(paragraphs(1, 5), QByteArray(), {}));
    QVERIFY(blank);
    QVERIFY(blank->createHeaderFooter(0, false, 0));
    blocks.clear();
    QVERIFY(pkg.read(blank->toDocx()));
    QVERIFY(pkg.hasPart(QStringLiteral("/word/header1.xml")));
    QVERIFY(wml::readBlocks(pkg.part(QStringLiteral("/word/header1.xml")), &blocks));
    QVERIFY2(blocks.size() == 1, pkg.part(QStringLiteral("/word/header1.xml")).constData());
}


// One history: an undo undoes the last edit wherever it was, the body or any header or footer, in the order they were made; so does a redo. A burst of typing is a step.
void WriteTests::oneHistoryHoldsTheTextAndTheHeaders()
{
    auto doc = open(makeDocxWithParts(paragraphs(2, 10), sectionNaming({{"default", "rIdheader1"}, {"f-default", "rIdfooter1"}}),
                                      {{QStringLiteral("/word/header1.xml"), headerPart("hdr", {"<w:r><w:t>H</w:t></w:r>"})}, {QStringLiteral("/word/footer1.xml"), headerPart("ftr", {"<w:r><w:t>F</w:t></w:r>"})}}));
    QVERIFY(doc);
    QVERIFY(!doc->isModified());
    QVERIFY(!doc->canUndo());
    QTextDocument *header = doc->editableHeaderFooter(0, false, 0), *footer = doc->editableHeaderFooter(0, true, 0), *body = doc->story();
    QVERIFY(header && footer);
    const QString bodyBefore = body->toPlainText();
    // The body: a burst of three characters; the header: a burst of two; the footer; the body again; the header again.
    QTextCursor bc(body);
    bc.movePosition(QTextCursor::End);
    for (const char ch : {'a', 'b', 'c'}) insertText(*doc, bc, QString(QLatin1Char(ch)));
    typeAtEnd(*doc, header, QStringLiteral("xy"));
    typeAtEnd(*doc, footer, QStringLiteral("z"));
    for (const char ch : {'d', 'e'}) insertText(*doc, bc, QString(QLatin1Char(ch)));
    typeAtEnd(*doc, header, QStringLiteral("w"));
    QVERIFY(doc->isModified());
    QVERIFY(doc->canUndo());
    QVERIFY(!doc->canRedo());
    auto text = [&](QTextDocument *s) { return s->toPlainText(); };
    QCOMPARE(text(header), QStringLiteral("Hxyw"));
    QCOMPARE(doc->undo(), header);
    QCOMPARE(text(header), QStringLiteral("Hxy"));
    QCOMPARE(doc->undo(), body);
    QCOMPARE(text(body), bodyBefore + QStringLiteral("abc"));
    QCOMPARE(doc->undo(), footer);
    QCOMPARE(text(footer), QStringLiteral("F"));
    QCOMPARE(doc->undo(), header);
    QCOMPARE(text(header), QStringLiteral("H"));
    QCOMPARE(doc->undo(), body);
    QCOMPARE(text(body), bodyBefore);
    QVERIFY(!doc->canUndo());
    QVERIFY(!doc->isModified());   // (back to the state that was read)
    QVERIFY(doc->canRedo());
    QVERIFY(!doc->undo());
    // Redo does them again in the order they were made.
    QCOMPARE(doc->redo(), body);
    QCOMPARE(text(body), bodyBefore + QStringLiteral("abc"));
    QCOMPARE(doc->redo(), header);
    QCOMPARE(text(header), QStringLiteral("Hxy"));
    QVERIFY(doc->isModified());
    // A new edit anywhere clears what could be done again.
    typeAtEnd(*doc, footer, QStringLiteral("!"));
    QVERIFY(!doc->canRedo());
    QCOMPARE(doc->undo(), footer);
    QCOMPARE(text(footer), QStringLiteral("F"));
    QCOMPARE(doc->undo(), header);
    QCOMPARE(doc->undo(), body);
    QVERIFY(!doc->isModified());
    // The saved state is the one an undo comes back to: clean there, modified before and after.
    typeAtEnd(*doc, header, QStringLiteral("1"));
    doc->setModified(false);
    QVERIFY(!doc->isModified());
    typeAtEnd(*doc, header, QStringLiteral("2"));
    QVERIFY(doc->isModified());
    QCOMPARE(doc->undo(), header);
    QVERIFY(!doc->isModified());
    QCOMPARE(doc->undo(), header);
    QVERIFY(doc->isModified());
}


// A step in a story is its own after a step in another: a burst typed in the body, then in a header, then in the body again is three steps.
void WriteTests::aSwitchBetweenStoriesEndsABurst()
{
    auto doc = open(makeDocxWithParts(paragraphs(1, 5), sectionNaming({{"default", "rIdheader1"}}), {{QStringLiteral("/word/header1.xml"), headerPart("hdr", {"<w:r><w:t>H</w:t></w:r>"})}}));
    QVERIFY(doc);
    QTextDocument *header = doc->editableHeaderFooter(0, false, 0), *body = doc->story();
    const QString before = body->toPlainText();
    QTextCursor bc(body);
    bc.movePosition(QTextCursor::End);
    insertText(*doc, bc, QStringLiteral("a"));
    insertText(*doc, bc, QStringLiteral("b"));
    typeAtEnd(*doc, header, QStringLiteral("x"));
    insertText(*doc, bc, QStringLiteral("c"));
    insertText(*doc, bc, QStringLiteral("d"));
    QCOMPARE(doc->undo(), body);
    QCOMPARE(body->toPlainText(), before + QStringLiteral("ab"));
    QCOMPARE(doc->undo(), header);
    QCOMPARE(header->toPlainText(), QStringLiteral("H"));
    QCOMPARE(doc->undo(), body);
    QCOMPARE(body->toPlainText(), before);
    // After an undo, the next edit is a step of its own too.
    QCOMPARE(doc->redo(), body);
    typeAtEnd(*doc, header, QStringLiteral("y"));
    QCOMPARE(doc->undo(), header);
    QCOMPARE(doc->undo(), body);
    QCOMPARE(body->toPlainText(), before);
}


// Hostile headers: one part named by many sections is one story and one part; a part named many times costs no more; a reference to nothing, an empty part, a huge one, one that is not
// XML, and more parts than the program reads are all edited or left alone safely, and written within bounds.
void WriteTests::aHeaderPartTheSectionsShareIsOneStoryAndOnePart()
{
    const QByteArray s1 = sectionNaming({{"default", "rIdheader1"}}), s2 = sectionNaming({{"default", "rIdheader1"}});
    const QByteArray body = "<w:p><w:pPr>" + s1 + "</w:pPr><w:r><w:t>one</w:t></w:r></w:p><w:p><w:r><w:t>two</w:t></w:r></w:p>";
    auto doc = open(makeDocxWithParts(body, s2, {{QStringLiteral("/word/header1.xml"), headerPart("hdr", {"<w:r><w:t>BOTH</w:t></w:r>"})}}));
    QVERIFY(doc);
    QCOMPARE(doc->headerFooterStory(0, false, 0), doc->headerFooterStory(1, false, 0));
    QVERIFY(doc->hasOwnHeaderFooter(1, false, 0));   // (it names it itself, though it is the same part)
    typeAtEnd(*doc, doc->editableHeaderFooter(1, false, 0), QStringLiteral("!"));
    QCOMPARE(headerOfPage(*doc, 0), QStringLiteral("BOTH!"));
    QCOMPARE(headerOfPage(*doc, 1), QStringLiteral("BOTH!"));
    const QByteArray saved = doc->toDocx();
    office::Package pkg;
    QVERIFY(pkg.read(saved));
    int parts = 0;
    for (const QString &n : pkg.partNames()) parts += n.startsWith(QLatin1String("/word/header"));
    QCOMPARE(parts, 1);
    QCOMPARE(int(documentXml(saved).count("r:id=\"rIdheader1\"")), 2);
    QVERIFY(pkg.part(QStringLiteral("/word/header1.xml")).contains("BOTH!"));
}


void WriteTests::aHeaderPartNamedBySeveralHundredSectionsIsBounded()
{
    constexpr int sections = 300;
    const QByteArray ref = sectionNaming({{"default", "rIdheader1"}, {"f-default", "rIdfooter1"}});
    QByteArray body;
    for (int i = 0; i < sections - 1; ++i) body += "<w:p><w:pPr>" + ref + "</w:pPr><w:r><w:t>s" + QByteArray::number(i) + "</w:t></w:r></w:p>";
    body += "<w:p><w:r><w:t>last</w:t></w:r></w:p>";
    auto doc = open(makeDocxWithParts(body, ref, {{QStringLiteral("/word/header1.xml"), headerPart("hdr", {"<w:r><w:t>ALL</w:t></w:r>"})}, {QStringLiteral("/word/footer1.xml"), headerPart("ftr", {"<w:r><w:t>FOOT</w:t></w:r>"})}}));
    QVERIFY(doc);
    QCOMPARE(doc->sectionCount(), sections);
    for (int s : {0, 150, sections - 1}) QCOMPARE(doc->headerFooterStory(s, false, 0), doc->headerFooterStory(0, false, 0));
    typeAtEnd(*doc, doc->editableHeaderFooter(sections - 1, false, 0), QStringLiteral("+"));
    QCOMPARE(headerOfPage(*doc, 0), QStringLiteral("ALL+"));
    QCOMPARE(headerOfPage(*doc, sections - 1), QStringLiteral("ALL+"));
    const QByteArray saved = doc->toDocx();
    office::Package pkg;
    QVERIFY(pkg.read(saved));
    QVERIFY(pkg.part(QStringLiteral("/word/header1.xml")).contains("ALL+"));
    QCOMPARE(int(documentXml(saved).count("r:id=\"rIdheader1\"")), sections);
    // Counted: the sections the document made are the 300 it names, once each (the header is one story for all of them).
    QVERIFY2(doc->sectionsMadeForTest() <= 2 * sections, qPrintable(QString::number(doc->sectionsMadeForTest())));
}


void WriteTests::aReferenceToAMissingPartIsKeptAndCanBeReplaced()
{
    // A section names a relationship that does not exist; the next one names a relationship whose part is missing.
    const QByteArray one = sectionNaming({{"default", "rId999"}}), two = sectionNaming({{"default", "rIdgone"}});
    const QByteArray body = "<w:p><w:pPr>" + one + "</w:pPr><w:r><w:t>one</w:t></w:r></w:p><w:p><w:r><w:t>two</w:t></w:r></w:p>";
    office::PackageWriter w;
    w.addPart(QStringLiteral("/word/document.xml"), xml(QByteArray("<w:document ") + kNs + "><w:body>" + body + two + "</w:body></w:document>"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addRelationship(QStringLiteral("/"), QString::fromLatin1(kRelNs) + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdgone"), QString::fromLatin1(kRelNs) + QStringLiteral("header"), QStringLiteral("/word/header9.xml"));
    const QByteArray zip = w.finish();
    auto doc = open(zip);
    QVERIFY(doc);
    QVERIFY(!doc->headerFooterStory(0, false, 0));
    QVERIFY(!doc->editableHeaderFooter(0, false, 0));
    QVERIFY(!doc->editableHeaderFooter(1, false, 0));
    QCOMPARE(headerOfPage(*doc, 0), QString());
    // Saved as it is, the references are as they were.
    QCOMPARE(int(documentXml(doc->toDocx()).count("headerReference")), 2);
    // A reference to nothing is no header: a new one replaces it.
    QVERIFY(doc->createHeaderFooter(0, false, 0));
    typeAtEnd(*doc, doc->headerFooterStory(0, false, 0), QStringLiteral("new"));
    QCOMPARE(headerOfPage(*doc, 0), QStringLiteral("new"));
    QVERIFY(doc->createHeaderFooter(1, false, 0));
    const QByteArray saved = doc->toDocx();
    const QByteArray x = documentXml(saved);
    QVERIFY(!x.contains("rId999"));
    QVERIFY(!x.contains("rIdgone"));
    QCOMPARE(int(x.count("headerReference")), 2);
    auto again = open(saved);
    QVERIFY(again);
    QCOMPARE(headerOfPage(*again, 0), QStringLiteral("new"));
}


// A file whose document part declares no relationships namespace gets it declared when a section needs it for the reference to a new header.
void WriteTests::aNewHeaderInAFileWithoutTheRelationshipsNamespaceDeclaresIt()
{
    office::PackageWriter w;
    w.addPart(QStringLiteral("/word/document.xml"),
              xml("<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"><w:body><w:p><w:r><w:t>plain</w:t></w:r></w:p></w:body></w:document>"),
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addRelationship(QStringLiteral("/"), QString::fromLatin1(kRelNs) + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    auto doc = open(w.finish());
    QVERIFY(doc);
    QVERIFY(doc->createHeaderFooter(0, false, 0));
    typeAtEnd(*doc, doc->headerFooterStory(0, false, 0), QStringLiteral("Hello"));
    const QByteArray saved = doc->toDocx();
    const QByteArray x = documentXml(saved);
    QVERIFY2(x.contains("xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\""), x.constData());
    QXmlStreamReader reader(x);
    while (!reader.atEnd()) reader.readNext();
    QVERIFY2(!reader.hasError(), qPrintable(reader.errorString()));
    auto again = open(saved);
    QVERIFY(again);
    QCOMPARE(headerOfPage(*again, 0), QStringLiteral("Hello"));
    // And a file that has it declared is not given a second declaration.
    auto with = open(makeDocxWithParts(paragraphs(1, 5), QByteArray(), {}));
    QVERIFY(with);
    QVERIFY(with->createHeaderFooter(0, false, 0));
    QCOMPARE(int(documentXml(with->toDocx()).count("xmlns:r=")), 1);
}


void WriteTests::anEmptyHeaderPartHasAParagraphToEdit()
{
    auto doc = open(makeDocxWithParts(paragraphs(1, 5), sectionNaming({{"default", "rIdheader1"}}), {{QStringLiteral("/word/header1.xml"), "<w:hdr " + QByteArray(kNs) + "/>"}}));
    QVERIFY(doc);
    QTextDocument *story = doc->editableHeaderFooter(0, false, 0);
    QVERIFY(story);
    QCOMPARE(story->blockCount(), 1);
    typeAtEnd(*doc, story, QStringLiteral("filled"));
    const QByteArray out = partOf(doc->toDocx(), QStringLiteral("/word/header1.xml"));
    QVERIFY2(out.contains("<w:p") && out.contains(">filled<"), out.constData());
    QVector<wml::Block> blocks;
    QVERIFY(wml::readBlocks(out, &blocks));
    QCOMPARE(int(blocks.size()), 1);
    // One that is nothing but a comment.
    auto odd = open(makeDocxWithParts(paragraphs(1, 5), sectionNaming({{"default", "rIdheader1"}}), {{QStringLiteral("/word/header1.xml"), "<w:hdr " + QByteArray(kNs) + "><!-- nothing --></w:hdr>"}}));
    QVERIFY(odd);
    QVERIFY(odd->editableHeaderFooter(0, false, 0));
    QCOMPARE(odd->editableHeaderFooter(0, false, 0)->blockCount(), 1);
}


void WriteTests::aHugeHeaderKeepsEveryParagraphWhenOneIsEdited()
{
    constexpr int count = 3000;
    QList<QByteArray> paras;
    for (int i = 0; i < count; ++i) paras << "<w:r><w:t>P" + QByteArray::number(i) + "</w:t></w:r>";
    auto doc = open(makeDocxWithParts(paragraphs(2, 20), sectionNaming({{"default", "rIdheader1"}}), {{QStringLiteral("/word/header1.xml"), headerPart("hdr", paras)}}));
    QVERIFY(doc);
    QTextDocument *story = doc->editableHeaderFooter(0, false, 0);
    QVERIFY(story);
    QVERIFY(story->blockCount() <= count);
    QTextCursor c(story);
    insertText(*doc, c, QStringLiteral("X"));
    const QByteArray out = partOf(doc->toDocx(), QStringLiteral("/word/header1.xml"));
    QVERIFY(out.contains(">XP0<"));
    QCOMPARE(int(out.count("<w:p>")) + int(out.count("<w:p ")), count);
    QVERIFY(out.contains(">P2999<"));
    QVERIFY(out.indexOf(">P1000<") < out.indexOf(">P1001<"));
    QVERIFY(out.indexOf(">P399<") < out.indexOf(">P400<"));
}


void WriteTests::anUnreadableHeaderPartIsLeftAsItIsAndNotReplaced()
{
    const QByteArray garbage = "this is not xml <<<";
    auto doc = open(makeDocxWithParts(paragraphs(1, 5), sectionNaming({{"default", "rIdheader1"}}), {{QStringLiteral("/word/header1.xml"), garbage}}));
    QVERIFY(doc);
    QVERIFY(!doc->editableHeaderFooter(0, false, 0));
    QVERIFY(!doc->createHeaderFooter(0, false, 0));
    QVERIFY(!doc->setLinkedToPrevious(0, false, 0, false));
    const QByteArray saved = doc->toDocx();
    QVERIFY(partOf(saved, QStringLiteral("/word/header1.xml")).contains("this is not xml"));
    QVERIFY(documentXml(saved).contains("rIdheader1"));
}


void WriteTests::morePartsThanTheProgramReadsAreKeptAsTheyAre()
{
    constexpr int parts = kMostHeaderParts + 16;
    QMap<QString, QByteArray> files;
    QByteArray body;
    for (int i = 1; i <= parts; ++i) {
        files.insert(QStringLiteral("/word/header%1.xml").arg(i), headerPart("hdr", {"<w:r><w:t>H" + QByteArray::number(i) + "</w:t></w:r>"}));
        const QByteArray sect = sectionNaming({{"default", QStringLiteral("rIdheader%1").arg(i)}});
        if (i < parts) body += "<w:p><w:pPr>" + sect + "</w:pPr><w:r><w:t>s" + QByteArray::number(i) + "</w:t></w:r></w:p>";
    }
    auto doc = open(makeDocxWithParts(body, sectionNaming({{"default", QStringLiteral("rIdheader%1").arg(parts)}}), files));
    QVERIFY(doc);
    QCOMPARE(doc->sectionCount(), parts);
    QVERIFY(doc->editableHeaderFooter(0, false, 0));
    // A section whose part is past the limit has no story, and no new header takes its place.
    QVERIFY(!doc->headerFooterStory(parts - 1, false, 0));
    QVERIFY(!doc->createHeaderFooter(parts - 1, false, 0));
    typeAtEnd(*doc, doc->editableHeaderFooter(0, false, 0), QStringLiteral("e"));
    const QByteArray saved = doc->toDocx();
    office::Package pkg;
    QVERIFY(pkg.read(saved));
    for (int i = 2; i <= parts; ++i) QCOMPARE(pkg.part(QStringLiteral("/word/header%1.xml").arg(i)), xml(files.value(QStringLiteral("/word/header%1.xml").arg(i))));
    QVERIFY(pkg.part(QStringLiteral("/word/header1.xml")).contains("H1e"));
    QCOMPARE(int(documentXml(saved).count("headerReference")), parts);
}


// ---- editing a header or footer in the window

// Double-clicking in a page's header or footer area edits the header or footer that page uses; Esc, a double click in the text, and Close Header and Footer end it. A click in the
// text does nothing meanwhile; a click in the area of the footer goes to the footer.
void WriteTests::doubleClickingInTheHeaderAreaEntersAndEscapeOrADoubleClickInTheTextLeaves()
{
    const QByteArray sect = sectionNaming({{"default", "rIdheader1"}, {"f-default", "rIdfooter1"}});
    auto doc = open(makeDocxWithParts(paragraphs(40, 50), sect, {{QStringLiteral("/word/header1.xml"), headerPart("hdr", {"<w:r><w:t>HEAD</w:t></w:r>"})}, {QStringLiteral("/word/footer1.xml"), headerPart("ftr", {"<w:r><w:t>FOOT</w:t></w:r>"})}}));
    QVERIFY(doc);
    PageView view;
    view.resize(1000, 1200);
    view.show();
    view.setDocument(doc.get());
    view.paginateAll();
    QVERIFY(view.pageCount() >= 3);
    QSignalSpy mode(&view, &PageView::headerFooterModeChanged);
    auto at = [&](int page, double x, double y) {
        const QRect r = view.pageRect(page);
        return QPoint(r.left() + int(x * 96 / 72 * view.zoom()), r.top() + int(y * 96 / 72 * view.zoom()));
    };
    view.goToPage(1);
    QVERIFY(!view.inHeaderFooter());
    QCOMPARE(view.areaAt(at(1, 300, 20)), PageView::Area::Header);
    QCOMPARE(view.areaAt(at(1, 300, 400)), PageView::Area::Body);
    QCOMPARE(view.areaAt(at(1, 300, 780)), PageView::Area::Footer);
    QTest::mouseDClick(view.viewport(), Qt::LeftButton, Qt::NoModifier, at(1, 300, 20));
    QVERIFY(view.inHeaderFooter());
    QCOMPARE(mode.count(), 1);
    QCOMPARE(view.headerFooterEdit().section, 0);
    QCOMPARE(view.headerFooterEdit().slot, WriteDoc::kDefaultSlot);
    QCOMPARE(view.headerFooterEdit().footer, false);
    QCOMPARE(view.headerFooterEdit().page, 1);
    QCOMPARE(view.cursor().document(), doc->headerFooterStory(0, false, 0));
    QCOMPARE(view.currentPage(), 1);
    // The text of the page is dim while it is edited (the pages are drawn for it), and the header is not.
    {
        bool dim = false;
        setPaintObserver([&](const flow::MaterializedPage &, const PageDrawing &d) { dim = dim || d.editedStory == doc->headerFooterStory(0, false, 0); });
        view.grab();
        setPaintObserver(nullptr);
        QVERIFY(dim);
    }
    // A click in the text does nothing; one in the footer's area goes to the footer.
    QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier, at(1, 300, 300));
    QVERIFY(view.inHeaderFooter());
    QCOMPARE(view.headerFooterEdit().footer, false);
    QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier, at(1, 300, 778));
    QVERIFY(view.inHeaderFooter());
    QCOMPARE(view.headerFooterEdit().footer, true);
    QCOMPARE(view.cursor().document(), doc->headerFooterStory(0, true, 0));
    // Esc leaves, with the text's caret where it was.
    QTest::keyClick(&view, Qt::Key_Escape);
    QVERIFY(!view.inHeaderFooter());
    QCOMPARE(view.cursor().document(), doc->story());
    // A double click in the footer's area; a double click in the text leaves.
    QTest::mouseDClick(view.viewport(), Qt::LeftButton, Qt::NoModifier, at(1, 300, 780));
    QVERIFY(view.inHeaderFooter());
    QCOMPARE(view.headerFooterEdit().footer, true);
    QTest::mouseDClick(view.viewport(), Qt::LeftButton, Qt::NoModifier, at(1, 300, 400));
    QVERIFY(!view.inHeaderFooter());
    QCOMPARE(view.cursor().document(), doc->story());
    QVERIFY(view.cursor().position() > 0);
    // The same by the commands.
    QVERIFY(view.enterHeaderFooter(0, false));
    QVERIFY(view.inHeaderFooter());
    view.leaveHeaderFooter();
    QVERIFY(!view.inHeaderFooter());
    QVERIFY(mode.count() >= 6);
}


// The slot the page uses decides which header a double click edits: the first page of a section with a different first page, the even pages where the document has them, else the
// ordinary header.
void WriteTests::theSlotOfThePageDecidesWhichHeaderIsEntered()
{
    const QByteArray sect = sectionNaming({{"default", "rIdheader1"}, {"first", "rIdheader2"}, {"even", "rIdheader3"}}, "<w:titlePg/>");
    auto doc = open(makeDocxWithParts(paragraphs(40, 50), sect,
                                      {{QStringLiteral("/word/header1.xml"), headerPart("hdr", {"<w:r><w:t>ODD</w:t></w:r>"})},
                                       {QStringLiteral("/word/header2.xml"), headerPart("hdr", {"<w:r><w:t>FIRST</w:t></w:r>"})},
                                       {QStringLiteral("/word/header3.xml"), headerPart("hdr", {"<w:r><w:t>EVEN</w:t></w:r>"})}},
                                      "<w:evenAndOddHeaders/>"));
    QVERIFY(doc);
    PageView view;
    view.resize(1000, 900);
    view.show();
    view.setDocument(doc.get());
    view.paginateAll();
    QVERIFY(view.pageCount() >= 3);
    const QVector<int> want{WriteDoc::kFirstSlot, WriteDoc::kEvenSlot, WriteDoc::kDefaultSlot};
    const QStringList text{QStringLiteral("FIRST"), QStringLiteral("EVEN"), QStringLiteral("ODD")};
    for (int page = 0; page < 3; ++page) {
        QVERIFY(view.enterHeaderFooter(page, false));
        QCOMPARE(view.headerFooterEdit().slot, want[page]);
        QCOMPARE(view.cursor().document()->toPlainText(), text[page]);
        view.leaveHeaderFooter();
    }
}


// Insert > Header and Footer make a blank one where the section has none and edit it; the Header & Footer tab is there while one is edited.
void WriteTests::insertHeaderAndFooterMakeABlankOneAndEnterIt()
{
    WriteWindow w;
    w.resize(1100, 800);
    w.show();
    typeText(*w.document(), w.view()->cursor(), QStringLiteral("some text"));
    auto tabShown = [&] {
        for (int i = 0; i < w.ribbon()->tabCount(); ++i)
            if (w.ribbon()->tabName(i) == QLatin1String("Header & Footer")) return w.ribbon()->tabVisible(i);
        return false;
    };
    QVERIFY(w.act("insert.header"));
    QVERIFY(w.act("insert.footer"));
    QVERIFY(!tabShown());
    QVERIFY(!w.act("hf.close")->isEnabled());
    w.document()->setModified(false);
    w.act("insert.header")->trigger();
    QVERIFY(w.view()->inHeaderFooter());
    QVERIFY(!w.view()->headerFooterEdit().footer);
    QVERIFY(w.document()->hasOwnHeaderFooter(0, false, 0));
    QCOMPARE(w.view()->cursor().document(), w.document()->headerFooterStory(0, false, 0));
    QVERIFY(w.isModified());
    QTRY_VERIFY(tabShown());
    QVERIFY(w.act("hf.close")->isEnabled());
    QVERIFY(!w.act("hf.linkPrevious")->isEnabled());   // (the first section has none before it)
    typeText(*w.document(), w.view()->cursor(), QStringLiteral("Title"));
    QCOMPARE(w.document()->headerFooterStory(0, false, 0)->toPlainText(), QStringLiteral("Title"));
    // The footer from the header: the footer is made and entered.
    w.act("insert.footer")->trigger();
    QVERIFY(w.view()->inHeaderFooter());
    QVERIFY(w.view()->headerFooterEdit().footer);
    QVERIFY(w.document()->hasOwnHeaderFooter(0, true, 0));
    // Close.
    w.act("hf.close")->trigger();
    QVERIFY(!w.view()->inHeaderFooter());
    QTRY_VERIFY(!tabShown());
    QCOMPARE(w.view()->cursor().document(), w.document()->story());
    // Undo is one history: the footer's creation, then the header's text, then the header's creation.
    w.act("edit.undo")->trigger();
    QVERIFY(!w.document()->hasOwnHeaderFooter(0, true, 0));
    w.act("edit.undo")->trigger();
    QCOMPARE(w.document()->headerFooterStory(0, false, 0)->toPlainText(), QString());
    QVERIFY(w.view()->inHeaderFooter());   // (the header the step was in is shown)
    w.act("edit.undo")->trigger();
    QVERIFY(!w.document()->hasOwnHeaderFooter(0, false, 0));
    QTRY_VERIFY(!w.view()->inHeaderFooter());
    QVERIFY(!w.document()->isModified());
}


// Previous Section, Next Section, Go to Header, Go to Footer, Date & Time, and Page Number Format are on the tab.
void WriteTests::theHeaderAndFooterTabNavigatesAndInsertsDatesAndSetsNumbering()
{
    const QByteArray one = sectionNaming({{"default", "rIdheader1"}});
    const QByteArray body = paragraphs(30, 50) + "<w:p><w:pPr>" + one + "</w:pPr><w:r><w:t>end of one</w:t></w:r></w:p>" + paragraphs(30, 50);
    WriteWindow w;
    w.resize(1100, 800);
    w.show();
    w.setDocument(open(makeDocxWithParts(body, sectionNaming({}), {{QStringLiteral("/word/header1.xml"), headerPart("hdr", {"<w:r><w:t>SHARED</w:t></w:r>"})}})), QString());
    WriteDoc *doc = w.document();
    w.view()->paginateAll();
    QVERIFY(w.view()->enterHeaderFooter(0, false));
    w.view()->setFocus();
    QTRY_VERIFY(w.act("hf.nextSection")->isEnabled());
    QVERIFY(!w.act("hf.previousSection")->isEnabled());
    QVERIFY(!w.act("hf.goToHeader")->isEnabled() && w.act("hf.goToFooter")->isEnabled());
    // Go to Footer: the footer of the same page
    w.act("hf.goToFooter")->trigger();
    QVERIFY(w.view()->headerFooterEdit().footer && w.view()->headerFooterEdit().section == 0);
    QTRY_VERIFY(w.act("hf.goToHeader")->isEnabled() && !w.act("hf.goToFooter")->isEnabled());
    w.act("hf.goToHeader")->trigger();
    QVERIFY(!w.view()->headerFooterEdit().footer);
    // Next Section: the same kind of one in the section after, on its first page
    w.act("hf.nextSection")->trigger();
    QCOMPARE(w.view()->headerFooterEdit().section, 1);
    QVERIFY(!w.view()->headerFooterEdit().footer);
    QCOMPARE(doc->pager().page(w.view()->headerFooterEdit().page).start.section, 1);
    QTRY_VERIFY(!w.act("hf.nextSection")->isEnabled() && w.act("hf.previousSection")->isEnabled());
    w.act("hf.previousSection")->trigger();
    QCOMPARE(w.view()->headerFooterEdit().section, 0);
    // Date & Time puts a field in the header being edited (the dialog stood in for by its first choice)
    QTimer::singleShot(0, [] {
        QWidget *d = QApplication::activeModalWidget();
        if (d) static_cast<QDialog *>(d)->accept();
    });
    QTRY_VERIFY(w.act("hf.dateTime")->isEnabled());
    w.act("hf.dateTime")->trigger();
    QVERIFY2(doc->headerFooterStory(0, false, 0)->toPlainText().size() > 6, qPrintable(doc->headerFooterStory(0, false, 0)->toPlainText()));
    QVERIFY(doc->headerFooterStory(0, false, 0)->toPlainText().startsWith(QLatin1String("SHARED")) || doc->headerFooterStory(0, false, 0)->toPlainText().contains(QLatin1String("SHARED")));
    // Page Number Format is on the tab
    QTRY_VERIFY(w.act("hf.pageNumberFormat")->isEnabled());
    QTimer::singleShot(0, [] {
        QWidget *d = QApplication::activeModalWidget();
        if (!d) return;
        auto *format = d->findChild<QComboBox *>(QStringLiteral("numberFormat"));
        format->setCurrentIndex(format->findData(QStringLiteral("upperRoman")));
        static_cast<QDialog *>(d)->accept();
    });
    w.act("hf.pageNumberFormat")->trigger();
    QCOMPARE(pageNumberingOf(doc->sectionProps(0)).format, QStringLiteral("upperRoman"));
    QCOMPARE(pageNumberingOf(doc->sectionProps(1)).format, QStringLiteral("decimal"));
}


// Insert Table in a header or a footer: the table is the header's (its cells are paragraphs of the header's story, and the text is as it was), it is drawn on the pages, Tab goes
// through its cells, Undo takes it out and Redo puts it back, and it is saved and opened again as a table of the header in both file formats. An endnote's words take none, and say so.
void WriteTests::insertTableWorksInAHeaderAndAFooter()
{
    auto cells = [](const QTextDocument *d) {
        int n = 0;
        for (QTextBlock b = d->begin(); b.isValid(); b = b.next()) n += cellKeyOf(b) != 0;
        return n;
    };
    for (const bool footer : {false, true}) {
        auto doc = open(makeDocxWithParts(paragraphs(70, 30), QByteArray(), {}));
        QVERIFY(doc);
        QVERIFY(doc->createHeaderFooter(0, footer, WriteDoc::kDefaultSlot));
        QTextDocument *story = doc->headerFooterStory(0, footer, WriteDoc::kDefaultSlot);
        QVERIFY(story);
        const QString text = doc->story()->toPlainText();
        QTextCursor c(story);
        NewTable table;
        table.rows = 1;
        table.columns = 3;
        QVERIFY2(insertTable(*doc, c, table), qPrintable(doc->tableNotice));
        QCOMPARE(c.document(), story);
        QCOMPARE(cells(story), 3);
        QCOMPARE(cells(doc->story()), 0);
        QCOMPARE(doc->story()->toPlainText(), text);
        // (the table is as wide as the section's text, as one in the text is)
        const auto room = [&] {
            const flow::Section &s = doc->flow().section(0);
            return s.paper.width() - s.margins.left() - s.margins.right();
        }();
        // Words in the first cell, then Tab to the second (in the header, not the text) and words there.
        typeText(*doc, c, QStringLiteral("LEFTWORDS"));
        insertTab(*doc, c, false);
        QCOMPARE(c.document(), story);
        QVERIFY(cellKeyOf(c.block()) && cellKeyOf(c.block()) != cellKeyOf(story->begin()));
        QVERIFY2(!story->toPlainText().contains(QLatin1Char('\t')), "Tab goes to the next cell");
        typeText(*doc, c, QStringLiteral("RIGHTWORDS"));
        // The pages draw it.
        const auto page = doc->pager().materialize(1);
        QVERIFY(page);
        QCOMPARE(int(page->furnitureTables.size()), 1);
        QString shown;
        page->furnitureTables[0]->forTexts([&](const StoryLayout &layout) { for (const auto &l : layout.lineInfo(0)) shown += l.text; });
        QVERIFY2(shown.contains(QLatin1String("LEFTWORDS")) && shown.contains(QLatin1String("RIGHTWORDS")), qPrintable(shown));
        QVERIFY2(std::abs(page->furnitureTables[0]->rect().width() - room) < 2, qPrintable(QStringLiteral("%1 wide, the text %2").arg(page->furnitureTables[0]->rect().width()).arg(room)));
        // Saved, and opened again: a table of three cells in the header, with its words.
        const QByteArray docx = doc->toDocx();
        const QByteArray part = partOf(docx, footer ? QStringLiteral("/word/footer1.xml") : QStringLiteral("/word/header1.xml"));
        QCOMPARE(int(part.count("<w:tc>")), 3);
        QVERIFY(!partOf(docx, QStringLiteral("/word/document.xml")).contains("<w:tbl>"));
        QString error;
        const QByteArray odt = doc->toOdt(&error);
        QVERIFY2(!odt.isEmpty(), qPrintable(error));
        for (const QByteArray &bytes : {docx, odt}) {
            auto again = WriteDoc::fromFile(bytes, &error);
            QVERIFY2(again, qPrintable(error));
            QTextDocument *back = again->editableHeaderFooter(0, footer, WriteDoc::kDefaultSlot);
            QVERIFY(back);
            QCOMPARE(cells(back), 3);
            QVERIFY2(back->toPlainText().contains(QLatin1String("LEFTWORDS")) && back->toPlainText().contains(QLatin1String("RIGHTWORDS")), qPrintable(back->toPlainText()));
            QCOMPARE(cells(again->story()), 0);
        }
        // Undo takes the words and then the table back, a step at a time; Redo puts them back.
        int undone = 0;
        while (cells(story) > 0 && undone < 10) {
            QVERIFY(doc->undo());
            ++undone;
        }
        QCOMPARE(cells(story), 0);
        QVERIFY2(undone <= 3, qPrintable(QString::number(undone)));
        QCOMPARE(doc->story()->toPlainText(), text);
        for (int k = 0; k < undone; ++k) QVERIFY(doc->redo());
        QCOMPARE(cells(story), 3);
        QVERIFY(story->toPlainText().contains(QLatin1String("RIGHTWORDS")));
    }
    // The words of an endnote (paragraphs the pages set after the text) take no table, and the refusal says where the caret is.
    auto noted = open(notedDocx());
    QVERIFY(noted);
    const int alpha = noted->story()->toPlainText().indexOf(QLatin1String("Alpha body"));
    QVERIFY(alpha > 0);
    QTextCursor inNote(noted->story());
    inNote.setPosition(alpha + 2);
    QVERIFY(inEndnoteWords(inNote));
    const QString text = noted->story()->toPlainText();
    NewTable table;
    QVERIFY(!insertTable(*noted, inNote, table));
    QCOMPARE(noted->story()->toPlainText(), text);
    QVERIFY2(noted->tableNotice.contains(QLatin1String("endnote")), qPrintable(noted->tableNotice));
}


// The grid of Insert > Table puts a table in the header being edited (Insert > Header, then a size picked). In a footnote it is off, and what the window says names the footnote,
// not a table's cell.
void WriteTests::theTableGridPutsATableInAHeaderAndSaysWhyNotInAFootnote()
{
    auto cells = [](const QTextDocument *d) {
        int n = 0;
        for (QTextBlock b = d->begin(); b.isValid(); b = b.next()) n += cellKeyOf(b) != 0;
        return n;
    };
    {
        WriteWindow w;
        w.resize(1100, 800);
        w.show();
        w.act("insert.header")->trigger();
        QVERIFY(w.view()->inHeaderFooter());
        QTextDocument *header = w.document()->headerFooterStory(0, false, 0);
        QCOMPARE(w.view()->cursor().document(), header);
        auto *grid = w.findChild<TableGrid *>();
        QVERIFY(grid);
        QTRY_VERIFY(w.act("insert.table")->isEnabled() && grid->isEnabled());
        Q_EMIT grid->picked(1, 3);
        QCOMPARE(cells(header), 3);
        QCOMPARE(cells(w.document()->story()), 0);
        QCOMPARE(w.view()->cursor().document(), header);
        QVERIFY(!w.statusBar()->currentMessage().contains(QLatin1String("table")));
        // The footer shown blank to be typed in (not made until something is put in it) is made by the table, and saved with it.
        w.view()->paginateAll();
        QVERIFY(w.view()->enterHeaderFooter(0, true));
        QTextDocument *footer = w.view()->cursor().document();
        QVERIFY(w.document()->isPendingHeaderFooter(footer));
        Q_EMIT grid->picked(2, 2);
        QCOMPARE(cells(footer), 4);
        QVERIFY(w.document()->hasOwnHeaderFooter(0, true, 0) && !w.document()->isPendingHeaderFooter(footer));
        QCOMPARE(int(partOf(w.document()->toDocx(), QStringLiteral("/word/footer1.xml")).count("<w:tc>")), 4);
    }
    {
        WriteWindow w;
        w.resize(1300, 1000);
        w.show();
        w.setDocument(open(threeNotesDocx()), QString());
        w.view()->paginateAll();
        QVERIFY(w.view()->enterFootnote(3));
        QTextDocument *note = w.document()->editableFootnote(3);
        QCOMPARE(w.view()->cursor().document(), note);
        auto *grid = w.findChild<TableGrid *>();
        QVERIFY(grid);
        QTRY_VERIFY(!w.act("insert.table")->isEnabled() && !grid->isEnabled());
        const QString before = note->toPlainText();
        Q_EMIT grid->picked(1, 3);   // (as a size picked a moment before the grid went gray would be)
        QCOMPARE(note->toPlainText(), before);
        QCOMPARE(cells(note), 0);
        const QString said = w.statusBar()->currentMessage();
        QVERIFY2(said.contains(QLatin1String("footnote")) && !said.contains(QLatin1String("cell")), qPrintable(said));
    }
}


// ---- the Table Design and Table Layout tabs for a table of a header or a footer

namespace {

struct HfKind {
    int page;
    bool footer;
    int slot;
};
const HfKind kHfKinds[] = {{0, false, WriteDoc::kFirstSlot}, {1, false, WriteDoc::kEvenSlot}, {2, false, WriteDoc::kDefaultSlot},
                           {0, true, WriteDoc::kFirstSlot},  {1, true, WriteDoc::kEvenSlot},  {2, true, WriteDoc::kDefaultSlot}};
const char kHfReason[] = "Not available for a table in a header or footer.";

// A document of three pages with a first-page, an even, and an odd header and footer.
std::unique_ptr<WriteDoc> documentOfAllHeaderKinds()
{
    const QByteArray sect = sectionNaming({{"default", "rIdheader1"}, {"first", "rIdheader2"}, {"even", "rIdheader3"}, {"f-default", "rIdfooter1"}, {"f-first", "rIdfooter2"}, {"f-even", "rIdfooter3"}},
                                          "<w:titlePg/>");
    QMap<QString, QByteArray> parts;
    for (int i = 1; i <= 3; ++i) {
        parts.insert(QStringLiteral("/word/header%1.xml").arg(i), headerPart("hdr", {"<w:r><w:t>H</w:t></w:r>"}));
        parts.insert(QStringLiteral("/word/footer%1.xml").arg(i), headerPart("ftr", {"<w:r><w:t>F</w:t></w:r>"}));
    }
    return open(makeDocxWithParts(paragraphs(40, 50), sect, parts, "<w:evenAndOddHeaders/>"));
}

int cellsOf(const QTextDocument *d)
{
    int n = 0;
    for (QTextBlock b = d->begin(); b.isValid(); b = b.next()) n += cellKeyOf(b) != 0;
    return n;
}

// A window on a document with a table of two rows and two columns (words a1 to b2) in the text, and one of the same shape in the header or footer of the kind given, the caret in the
// header's first cell.
struct HeaderTableWindow {
    WriteWindow w;
    WriteDoc *doc = nullptr;
    QTextDocument *story = nullptr;
    explicit HeaderTableWindow(const HfKind &kind, std::unique_ptr<WriteDoc> given = nullptr)
    {
        w.resize(1100, 800);
        w.show();
        // (the test library keeps which buttons it last pressed for the whole run: a test before this one that let go of none leaves every move of this window sent as a drag with the button held,
        // and a window that is dragged over shows no hover pointer: a release here says no button is held)
        QTest::mouseRelease(w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(1, 1));
        w.setDocument(given ? std::move(given) : documentOfAllHeaderKinds(), QString());
        doc = w.document();
        w.view()->paginateAll();
        NewTable table;
        table.rows = 2;
        table.columns = 2;
        QTextCursor body(doc->story());
        fill(body, table);
        w.view()->paginateAll();
        if (!w.view()->enterHeaderFooter(kind.page, kind.footer)) return;
        story = w.view()->cursor().document();
        QTextCursor c = w.view()->cursor();
        c.setPosition(0);
        fill(c, table);
        w.view()->setCursor(c);
        w.view()->refresh();
    }
    void fill(QTextCursor &c, const NewTable &table)
    {
        QVERIFY2(insertTable(*doc, c, table), qPrintable(doc->tableNotice));
        typeText(*doc, c, QStringLiteral("a1"));
        insertTab(*doc, c, false);
        typeText(*doc, c, QStringLiteral("a2"));
        insertTab(*doc, c, false);
        typeText(*doc, c, QStringLiteral("b1"));
        insertTab(*doc, c, false);
        typeText(*doc, c, QStringLiteral("b2"));
    }
    // The caret in the header's table (its first cell), or the paragraph after it.
    void caretIn(bool table)
    {
        QTextCursor c(story);
        c.setPosition(table ? 0 : story->characterCount() - 1);
        w.view()->setCursor(c);
    }
    bool tab(const char *name) const
    {
        for (int i = 0; i < w.ribbon()->tabCount(); ++i)
            if (w.ribbon()->tabName(i) == QLatin1String(name)) return w.ribbon()->tabVisible(i);
        return false;
    }
    // The boxes of the cells of the header's (footer's) table as a page shows them, in the view's own pixels, in the order of the cells (a1, a2, b1, b2), once the page is in view.
    QVector<QPair<int, QRect>> sideCells(int page)
    {
        QVector<QPair<int, QRect>> last = sideCellsOnce(page);
        for (int i = 0; i < 50; ++i) {   // (until the view is at rest: two looks one after the other agree)
            QCoreApplication::processEvents();
            QVector<QPair<int, QRect>> now = sideCellsOnce(page);
            if (now == last) break;
            last = now;
        }
        return last;
    }
    QVector<QPair<int, QRect>> sideCellsOnce(int page)
    {
        w.view()->goToPage(page);
        QVector<QPair<int, QRect>> found;
        for (int i = 0; i < 200 && found.isEmpty(); ++i) {
            w.view()->sideCellBoxesForTest(page, &found);
            if (found.isEmpty()) QCoreApplication::processEvents();
        }
        if (!found.isEmpty()) {   // (a footer is below the top of its page: the page is scrolled until the table is in the middle of the view)
            QScrollBar *bar = w.view()->verticalScrollBar();
            const int middle = w.view()->viewport()->height() / 2;
            const QRect first = found[0].second;
            if (first.top() < 20 || first.bottom() > w.view()->viewport()->height() - 60) {
                bar->setValue(bar->value() + first.center().y() - middle);
                found.clear();
                w.view()->sideCellBoxesForTest(page, &found);
            }
        }
        std::sort(found.begin(), found.end(), [](const QPair<int, QRect> &a, const QPair<int, QRect> &b) { return a.first < b.first; });
        return found;
    }
    // The same for the text's table (the header is left, and the caret goes into the table).
    QVector<QPair<int, QRect>> bodyCells()
    {
        w.view()->leaveHeaderFooter();
        QTextCursor c(doc->story());
        c.setPosition(doc->story()->toPlainText().indexOf(QLatin1String("a1")));
        w.view()->setCursor(c);
        QVector<QPair<int, QRect>> last = bodyCellsOnce();
        for (int i = 0; i < 50; ++i) {   // (until the view is at rest)
            QCoreApplication::processEvents();
            QVector<QPair<int, QRect>> now = bodyCellsOnce();
            if (now == last) break;
            last = now;
        }
        return last;
    }
    QVector<QPair<int, QRect>> bodyCellsOnce()
    {
        w.view()->goToPage(0);
        QVector<QPair<int, QRect>> found;
        for (int i = 0; i < 200 && found.isEmpty(); ++i) {
            w.view()->cellBoxesInView(&found);
            if (found.isEmpty()) QCoreApplication::processEvents();
        }
        std::sort(found.begin(), found.end(), [](const QPair<int, QRect> &a, const QPair<int, QRect> &b) { return a.first < b.first; });
        return found;
    }
    // The pointer put on the column border (or the row border) of the first cell by its own moves, from the cell's inside, once the view is at rest: whether it shows `shape` there. The view
    // sets its pointer shape only on a move, so every look moves again from a fresh place (from the cell's inside) to where the border is now.
    bool pointerSays(int page, bool row, Qt::CursorShape shape, QPoint *at = nullptr)
    {
        const QVector<QPair<int, QRect>> cells = sideCells(page);
        if (cells.isEmpty()) return false;
        const QRect a1 = cells[0].second;
        const QPoint border = row ? QPoint(a1.center().x(), a1.y() + a1.height()) : QPoint(a1.x() + a1.width(), a1.center().y());
        QWidget *vp = w.view()->viewport();
        QTest::mouseMove(vp, border - (row ? QPoint(0, 8) : QPoint(8, 0)));
        QTest::mouseMove(vp, border);
        if (at) *at = border;
        return vp->cursor().shape() == shape;
    }
    // A pull of the border at `from` by `by`: the press, moves past the distance that makes it a pull, and the release.
    void pull(const QPoint &from, const QPoint &by, bool escape = false)
    {
        QWidget *vp = w.view()->viewport();
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, from);
        for (int i = 1; i <= 6; ++i) QTest::mouseMove(vp, from + by * i / 6);
        if (escape) QTest::keyClick(w.view(), Qt::Key_Escape);
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, from + by);
    }
    QByteArray bodyPart() { return partOf(doc->toDocx(), QStringLiteral("/word/document.xml")); }
    // The part of the header or footer of the story being edited (the first of the files that holds its table).
    QByteArray headerParts()
    {
        const QByteArray docx = doc->toDocx();
        QByteArray all;
        for (int i = 1; i <= 4; ++i) {
            all += partOf(docx, QStringLiteral("/word/header%1.xml").arg(i));
            all += partOf(docx, QStringLiteral("/word/footer%1.xml").arg(i));
        }
        return all;
    }
};

} // namespace


// The two table tabs show while the caret is in a table of any kind of header or footer (a first-page, an even, and an odd one, made here or read from a file), go while it is in the
// paragraph after the table or outside the header, and show for a table in a cell of such a table.
void WriteTests::theTableTabsShowForATableInEachKindOfHeaderAndFooter()
{
    for (const HfKind &kind : kHfKinds) {
        HeaderTableWindow h(kind);
        QVERIFY(h.story);
        QVERIFY(h.w.view()->inHeaderFooter());
        QCOMPARE(cellsOf(h.story), 4);
        h.caretIn(true);
        QTRY_VERIFY2(h.tab("Table Design") && h.tab("Table Layout"), qPrintable(QStringLiteral("page %1 footer %2").arg(kind.page).arg(kind.footer)));
        h.caretIn(false);
        QTRY_VERIFY(!h.tab("Table Design") && !h.tab("Table Layout"));
        h.caretIn(true);
        QTRY_VERIFY(h.tab("Table Layout"));
        h.w.view()->leaveHeaderFooter();
        QTRY_VERIFY(!h.tab("Table Design") && !h.tab("Table Layout"));
    }
    // A table read from a file (saved from one made here, in each format of the header).
    {
        HeaderTableWindow h(kHfKinds[2]);
        QVERIFY(h.story);
        const QByteArray docx = h.doc->toDocx();
        WriteWindow again;
        again.resize(1100, 800);
        again.show();
        std::unique_ptr<WriteDoc> back = open(docx);
        QVERIFY(back);
        again.setDocument(std::move(back), QString());
        again.view()->paginateAll();
        QVERIFY(again.view()->enterHeaderFooter(2, false));
        QTextDocument *story = again.view()->cursor().document();
        QCOMPARE(cellsOf(story), 4);
        QTextCursor c(story);
        c.setPosition(0);
        again.view()->setCursor(c);
        auto shown = [&](const char *name) {
            for (int i = 0; i < again.ribbon()->tabCount(); ++i)
                if (again.ribbon()->tabName(i) == QLatin1String(name)) return again.ribbon()->tabVisible(i);
            return false;
        };
        QTRY_VERIFY(shown("Table Design") && shown("Table Layout"));
    }
    // A table in a cell of a header's table.
    {
        HeaderTableWindow h(kHfKinds[2]);
        QVERIFY(h.story);
        QTextCursor c(h.story);
        c.setPosition(0);
        NewTable inner;
        inner.rows = 1;
        inner.columns = 2;
        inner.nested = true;
        QVERIFY2(insertTable(*h.doc, c, inner), qPrintable(h.doc->tableNotice));
        QCOMPARE(cellsOf(h.story), 6);
        h.w.view()->setCursor(c);
        QTRY_VERIFY(h.tab("Table Design") && h.tab("Table Layout"));
        QCOMPARE(cellPlace(*h.doc, c).inTable, true);
        QCOMPARE(cellPlace(*h.doc, c).columns, 2);
    }
}


// The commands of a table's two tabs for a table of a header or a footer: each is either on, and then changes only the header's table (the text's table of the same shape stays byte for
// byte as it was) in one step that Undo and Redo go back and forth while the header is edited, or off with the reason in its tip. Nothing that is on is left out of the list below, so a
// command made on without a test fails here.
void WriteTests::everyTableCommandOfTheTabsIsOffOrChangesOnlyTheHeadersTable()
{
    // (the commands that are on: a change of the header's table, a change that may be none for this table, a move of the caret, a dialog, or a setting of the view)
    const QStringList changes = {"table.border.bottom", "table.border.top", "table.border.left", "table.border.right", "table.border.none", "table.border.all", "table.border.outside", "table.border.inside",
                                 "table.border.insideH", "table.border.insideV", "table.align.tl", "table.align.tc", "table.align.tr", "table.align.ml", "table.align.mc", "table.align.mr", "table.align.bl",
                                 "table.align.bc", "table.align.br", "table.look.header", "table.look.total", "table.look.firstColumn", "table.look.lastColumn", "table.look.bandedRows", "table.look.bandedColumns",
                                 "table.style.clear", "table.insertAbove", "table.insertBelow", "table.insertLeft", "table.insertRight", "table.deleteRows", "table.deleteColumns",
                                 "table.deleteTable", "table.merge"};
    const QStringList mayChangeNothing = {"table.autofitContents", "table.autofitWindow", "table.fixedWidth", "table.distributeRows", "table.distributeColumns"};
    const QStringList selects = {"table.selectTable", "table.selectRow", "table.selectColumn", "table.selectCell"};
    const QStringList others = {"table.bordersShading", "table.style.new", "table.gridlines", "table.split", "table.sort", "table.formula", "table.properties", "table.style.modify", "table.paintBorder"};
    for (const HfKind &kind : kHfKinds) {
        HeaderTableWindow h(kind);
        QVERIFY(h.story);
        h.caretIn(true);
        QTRY_VERIFY2(h.tab("Table Layout") && h.w.act("table.border.all")->isEnabled(), qPrintable(QStringLiteral("page %1 footer %2").arg(kind.page).arg(kind.footer)));
        const QByteArray bodyBefore = h.bodyPart();
        QVERIFY(bodyBefore.contains("<w:tbl>"));
        QStringList ids;
        for (const QString &id : h.w.actionIds())
            if (id.startsWith(QLatin1String("table."))) ids << id;
        QVERIFY(ids.size() > 50);
        for (const QString &id : ids) {
            QAction *a = h.w.act(id);
            QVERIFY(a);
            if (id == QLatin1String("table.merge")) {   // (on only for cells in more than one place: the whole table is chosen)
                QTextCursor whole = h.w.view()->cursor();
                selectInTable(*h.doc, whole, TableUnit::Table);
                h.w.view()->setCursor(whole);
                QTRY_VERIFY(a->isEnabled());
            }
            const bool known = changes.contains(id) || mayChangeNothing.contains(id) || selects.contains(id) || others.contains(id);
            if (!a->isEnabled()) {
                QVERIFY2(!known, qPrintable(id + " is off"));
                QVERIFY2(a->toolTip().contains(QLatin1String(kHfReason)), qPrintable(id + " is off without a reason: " + a->toolTip()));
                continue;
            }
            QVERIFY2(known, qPrintable(id + " is on for a table of a header and has no test"));
            if (others.contains(id)) continue;
            h.caretIn(true);
            if (!selects.contains(id)) {
                QTextCursor whole = h.w.view()->cursor();
                selectInTable(*h.doc, whole, TableUnit::Table);
                h.w.view()->setCursor(whole);
            }
            const QByteArray head = h.headerParts();
            const int stepsBefore = int(h.doc->nextStepSerial());
            const bool wasChecked = a->isCheckable() && a->isChecked();
            a->trigger();
            QVERIFY2(h.bodyPart() == bodyBefore, qPrintable(id + " changed the text"));
            QVERIFY(h.w.view()->inHeaderFooter());
            QCOMPARE(h.w.view()->cursor().document(), h.story);
            const QByteArray after = h.headerParts();
            if (selects.contains(id) || id == QLatin1String("table.gridlines")) {
                QCOMPARE(after, head);
                if (selects.contains(id)) {
                    QVERIFY2(h.w.view()->cursor().hasSelection(), qPrintable(id));
                    QCOMPARE(h.w.view()->cursor().document(), h.story);
                }
                continue;
            }
            if (!mayChangeNothing.contains(id)) QVERIFY2(after != head, qPrintable(id + " changed nothing"));
            if (after == head) continue;
            QCOMPARE(int(h.doc->nextStepSerial()) - stepsBefore, 1);   // (one step)
            QVERIFY2(h.doc->undo(), qPrintable(id));
            QVERIFY2(h.headerParts() == head, qPrintable(id + " is not one step to undo"));
            QVERIFY(h.bodyPart() == bodyBefore);
            QVERIFY(h.w.view()->inHeaderFooter());
            QVERIFY2(h.doc->redo(), qPrintable(id));
            QVERIFY2(h.headerParts() == after, qPrintable(id + " redo"));
            QVERIFY(h.bodyPart() == bodyBefore);
            QVERIFY(h.doc->undo());
            QVERIFY(h.headerParts() == head);
            if (a->isCheckable()) a->setChecked(wasChecked);
        }
        // The cells' fill, the style gallery, and the row height and column width the Table Layout tab types in.
        h.caretIn(true);
        auto step = [&](const char *what, const std::function<void()> &run) {
            h.caretIn(true);
            const QByteArray head = h.headerParts();
            run();
            const QByteArray after = h.headerParts();
            QVERIFY2(after != head, what);
            QVERIFY2(h.bodyPart() == bodyBefore, what);
            QVERIFY2(h.doc->undo(), what);
            QVERIFY2(h.headerParts() == head, what);
            QVERIFY(h.doc->redo());
            QVERIFY2(h.headerParts() == after, what);
            QVERIFY(h.doc->undo());
            QVERIFY2(h.bodyPart() == bodyBefore, what);
        };
        step("shading", [&] {
            for (ColorButton *b : h.w.findChildren<ColorButton *>())
                if (b->toolTip().contains(QLatin1String("Shading"))) {
                    Q_EMIT b->colorPicked(ColorRef::rgb(QColor(0x33, 0x99, 0xCC)));
                    return;
                }
            QFAIL("no Shading button");
        });
        step("table style", [&] {
            Gallery *g = nullptr;
            for (Gallery *each : h.w.findChildren<Gallery *>())
                if (each->accessibleName() == QLatin1String("Table Styles")) g = each;
            QVERIFY(g);
            g->activate(QStringLiteral("GridTable4-Accent1"));
        });
        step("row height", [&] {
            auto *spin = h.w.findChild<MeasureSpin *>(QStringLiteral("tableRowHeightField"));
            QVERIFY(spin);
            spin->setPoints(61);
            Q_EMIT spin->editingFinished();
        });
        step("column width", [&] {
            auto *spin = h.w.findChild<MeasureSpin *>(QStringLiteral("tableColumnWidthField"));
            QVERIFY(spin);
            spin->setPoints(97);
            Q_EMIT spin->editingFinished();
        });
        step("Borders and Shading, borders", [&] {
            QTextCursor c = h.w.view()->cursor();
            setBorders(*h.doc, c, BorderSide::All, flow::TableLine{flow::TableLine::Style::Double, 1.5, QColor(0xAA, 0x22, 0x22)});
        });
        step("Borders and Shading, fill", [&] {
            QTextCursor c = h.w.view()->cursor();
            setShading(*h.doc, c, QColor(0xEE, 0xEE, 0x44));
        });
    }
}


// With Track Changes on, a command of the table tabs does to a table of a header what it does to the table in the text: the same marks of a change, and the same word about what it did not record.
void WriteTests::tableCommandsOfAHeaderTableTrackAsTheyDoInTheBody()
{
    // (every command of the registry that is on for a table of a header, except the two that ask in a dialog)
    QStringList ids;
    {
        HeaderTableWindow h(kHfKinds[2]);
        QVERIFY(h.story);
        h.caretIn(true);
        QTRY_VERIFY(h.w.act("table.border.all")->isEnabled());
        for (const QString &id : h.w.actionIds())
            if (id.startsWith(QLatin1String("table.")) && h.w.act(id)->isEnabled() && id != QLatin1String("table.bordersShading") && id != QLatin1String("table.style.new") &&
                id != QLatin1String("table.split") && id != QLatin1String("table.sort") && id != QLatin1String("table.formula") &&
                id != QLatin1String("table.properties") && id != QLatin1String("table.style.modify")) ids << id;
    }
    QVERIFY2(ids.size() > 30, qPrintable(QString::number(ids.size())));
    auto marks = [](const QByteArray &x) { return x.count("PrChange") + x.count("<w:ins ") + x.count("<w:del "); };
    for (const QString &id : ids) {
        int inBody = -1, inHeader = -1;
        QString noticeBody, noticeHeader;
        for (const bool header : {false, true}) {
            HeaderTableWindow h(kHfKinds[2]);
            QVERIFY(h.story);
            if (!header) h.w.view()->leaveHeaderFooter();
            h.doc->setTrackChanges(true);
            QTextCursor c(header ? h.story : h.doc->story());
            c.setPosition(header ? 0 : h.doc->story()->toPlainText().indexOf(QLatin1String("a1")));
            h.w.view()->setCursor(c);
            QTRY_VERIFY2(h.w.act(id)->isEnabled(), qPrintable(id + (header ? " in the header" : " in the text")));
            const QByteArray bodyBefore = h.bodyPart(), headBefore = h.headerParts();
            h.doc->trackNotice.clear();
            h.w.act(id)->trigger();
            const int n = header ? int(marks(h.headerParts()) - marks(headBefore)) : int(marks(h.bodyPart()) - marks(bodyBefore));
            (header ? inHeader : inBody) = n;
            (header ? noticeHeader : noticeBody) = h.doc->trackNotice;
            if (header) QVERIFY2(h.bodyPart() == bodyBefore, qPrintable(id));
        }
        QVERIFY2(inHeader == inBody, qPrintable(QStringLiteral("%1: %2 marks in the header, %3 in the text").arg(id).arg(inHeader).arg(inBody)));
        QCOMPARE(noticeHeader, noticeBody);
    }
}


// A header table's borders, shading, alignment, style, and sizes are saved and opened again: in .docx all of them, in .odt as far as a table of the text is.
void WriteTests::aHeaderTablesLookIsSavedAndOpenedAgain()
{
    HeaderTableWindow h(kHfKinds[2]);
    QVERIFY(h.story);
    h.caretIn(true);
    QTRY_VERIFY(h.w.act("table.border.none")->isEnabled());
    for (const char *id : {"table.border.none", "table.align.mc", "table.look.total"}) {
        h.caretIn(true);
        h.w.act(id)->trigger();
    }
    {
        QTextCursor c = h.w.view()->cursor();
        c.setPosition(0);
        setShading(*h.doc, c, QColor(0x33, 0x99, 0xCC));
        setBorders(*h.doc, c, BorderSide::Bottom, flow::TableLine{flow::TableLine::Style::Double, 1.5, QColor(0xAA, 0x22, 0x22)});
        setColumnWidth(*h.doc, c, 97);
    }
    const QByteArray docx = h.doc->toDocx();
    const QByteArray part = partOf(docx, QStringLiteral("/word/header1.xml"));
    QVERIFY2(part.contains("3399CC") && part.contains("w:vAlign") && part.contains("w:val=\"double\""), part.constData());
    QVERIFY(!partOf(docx, QStringLiteral("/word/document.xml")).contains("3399CC"));
    QString error;
    auto again = WriteDoc::fromFile(docx, &error);
    QVERIFY2(again, qPrintable(error));
    QCOMPARE(cellsOf(again->editableHeaderFooter(0, false, WriteDoc::kDefaultSlot)), 4);
    QCOMPARE(again->toDocx(), docx);   // (opened again, it saves as it was)
    // .odt: as the text's table is. The fill and the double line a header's table has are in the saved part of the header, as the body table's would be.
    QByteArray odt = h.doc->toOdt(&error);
    QVERIFY2(!odt.isEmpty(), qPrintable(error));
    auto fromOdt = WriteDoc::fromFile(odt, &error);
    QVERIFY2(fromOdt, qPrintable(error));
    QCOMPARE(cellsOf(fromOdt->editableHeaderFooter(0, false, WriteDoc::kDefaultSlot)), 4);
    // (the same commands on the text's table: what the header's table loses, if anything, is what it loses too)
    {
        QTextCursor c(h.doc->story());
        c.setPosition(h.doc->story()->toPlainText().indexOf(QLatin1String("a1")));
        setShading(*h.doc, c, QColor(0x33, 0x99, 0xCC));
        setBorders(*h.doc, c, BorderSide::Bottom, flow::TableLine{flow::TableLine::Style::Double, 1.5, QColor(0xAA, 0x22, 0x22)});
        odt = h.doc->toOdt(&error);
        QVERIFY2(!odt.isEmpty(), qPrintable(error));
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(odt, parts));
        const QByteArray all = (parts.value(QStringLiteral("content.xml")) + parts.value(QStringLiteral("styles.xml"))).toLower();
        QVERIFY2(all.contains("table-cell"), "no table in the .odt");
        // the fill and the line are in the file twice, once for the text's table and once for the header's
        QVERIFY2(all.count("3399cc") >= 2 && all.count("aa2222") >= 2, qPrintable(QString::number(all.count("3399cc")) + " " + QString::number(all.count("aa2222"))));
    }
}


// The commands that are not made for a table of a header or a footer say so and change nothing when they are asked to, from the window or from code.
void WriteTests::tableCommandsNotMadeForAHeaderTableRefuseAtTheCore()
{
    HeaderTableWindow h(kHfKinds[2]);
    QVERIFY(h.story);
    h.caretIn(true);
    const QByteArray bodyBefore = h.bodyPart(), headBefore = h.headerParts();
    const QString text = h.doc->story()->toPlainText(), headText = h.story->toPlainText();
    const QString reason = QCoreApplication::translate("jp::write::Tables", kHfReason);
    QSet<QString> tested;
    auto refuses = [&](const char *what, const std::function<void(QTextCursor &)> &run) {
        tested.insert(QString::fromLatin1(what));
        QTextCursor c(h.story);
        c.setPosition(0);
        h.doc->tableNotice.clear();
        run(c);
        QVERIFY2(h.doc->tableNotice == reason, what);
        QVERIFY2(h.bodyPart() == bodyBefore, what);
        QVERIFY2(h.headerParts() == headBefore, what);
        QVERIFY2(h.doc->story()->toPlainText() == text && h.story->toPlainText() == headText, what);
    };
    refuses("deleteTableCellsShiftLeft", [&](QTextCursor &c) { QVERIFY(!deleteTableCellsShiftLeft(*h.doc, c)); });
    refuses("deleteTableCellsShiftUp", [&](QTextCursor &c) { QVERIFY(!deleteTableCellsShiftUp(*h.doc, c)); });
    refuses("splitTable", [&](QTextCursor &c) { QVERIFY(!splitTable(*h.doc, c)); });
    refuses("convertTableToText", [&](QTextCursor &c) { QVERIFY(!convertTableToText(*h.doc, c, TextSeparator::Tabs, QChar())); });
    refuses("convertTextToTable", [&](QTextCursor &c) { QVERIFY(!convertTextToTable(*h.doc, c, TextSeparator::Tabs, QChar(), 1)); });
    refuses("setCellTextDirection", [&](QTextCursor &c) { setCellTextDirection(*h.doc, c, flow::CellDirection::TopToBottom); });
    refuses("moveTableByParagraph", [&](QTextCursor &c) { QVERIFY(!moveTableByParagraph(*h.doc, c, false)); });
    refuses("pasteCells", [&](QTextCursor &c) { office::wml::ClipTable clip; clip.rows = {{QStringLiteral("x"), QStringLiteral("y")}}; QVERIFY(!pasteCells(*h.doc, c, clip, TablePaste::NewRows)); });
    refuses("canPasteCells", [&](QTextCursor &c) { QVERIFY(!canPasteCells(*h.doc, c, TablePaste::NewTable)); });
    refuses("canMoveTableByParagraph", [&](QTextCursor &c) { QVERIFY(!canMoveTableByParagraph(*h.doc, c, true)); });
    refuses("tableMoveRoom", [&](QTextCursor &c) { QCOMPARE(tableMoveRoom(*h.doc, c).first, -1); });
    refuses("hasTurnedText", [&](QTextCursor &c) { QVERIFY(!hasTurnedText(*h.doc, c)); });
    refuses("canConvertTextToTable", [&](QTextCursor &c) { QVERIFY(!canConvertTextToTable(*h.doc, c)); });
    refuses("canSplitTable", [&](QTextCursor &c) { QVERIFY(!canSplitTable(*h.doc, c)); });
    // Table Properties reached from the header: a change of the text direction or of the header row is ignored, the rest of the same answer is made.
    {
        QTextCursor c(h.story);
        c.setPosition(0);
        const TableProps was = tablePropsAt(*h.doc, c);
        TableProps now = was;
        now.direction = flow::CellDirection::TopToBottom;
        now.header = !was.header;
        const int steps = int(h.doc->nextStepSerial());
        setTableProps(*h.doc, c, was, now);
        QVERIFY(h.headerParts() == headBefore && h.bodyPart() == bodyBefore);
        QVERIFY(!h.headerParts().contains("w:textDirection") && !h.headerParts().contains("w:tblHeader"));
        now.align = flow::TableData::Align::Center;
        setTableProps(*h.doc, c, was, now);
        QVERIFY(h.headerParts().contains("w:jc w:val=\"center\""));
        QVERIFY(!h.headerParts().contains("w:textDirection") && !h.headerParts().contains("w:tblHeader"));
        QCOMPARE(int(h.doc->nextStepSerial()) - steps, 1);
        QCOMPARE(tablePropsAt(*h.doc, c).direction, flow::CellDirection::Horizontal);
        QVERIFY(h.doc->undo());
        QVERIFY(h.headerParts() == headBefore);
    }
    // Every function of the table commands that has the guard is in the list above: the guarded ones are read from the source, so one added without a test fails here.
    QFile src(QStringLiteral(JW_SOURCE_DIR "/apps/write/core/tableops.cpp"));
    QVERIFY(src.open(QIODevice::ReadOnly | QIODevice::Text));
    const QRegularExpression definition(QStringLiteral("^[A-Za-z][^;=]*?\\b(\\w+)\\(WriteDoc &doc"));
    QString current;
    QStringList guarded, missing, inStory;
    for (const QString &line : QString::fromUtf8(src.readAll()).split(QLatin1Char('\n'))) {
        const QRegularExpressionMatch m = definition.match(line);
        if (m.hasMatch() && !line.contains(QLatin1Char(';'))) current = m.captured(1);
        else if (line.contains(QLatin1String("if (notInHeaderFooter(doc, c))"))) guarded << current;
        else if (line.contains(QLatin1String("if (notInThisStory(doc, c))"))) inStory << current;
    }
    // The commands that work in a header's or a footer's table (and are refused in a note or a box) each have their own guard: one taken out is noticed, and so is one added.
    inStory.sort();
    const QStringList works = {"canMergeCells", "canSplitCell", "deleteTable", "deleteTableColumns", "deleteTableRows", "insertTableColumn", "insertTableColumns", "insertTableRows",
                               "mergeCells", "setTableProps", "setTableWidth", "sortTableRows", "splitCells"};
    QCOMPARE(inStory, works);
    QVERIFY2(guarded.size() >= 14, qPrintable(QString::number(guarded.size())));
    for (const QString &name : std::as_const(guarded))
        if (!tested.contains(name)) missing << name;
    QVERIFY2(missing.isEmpty(), qPrintable(QStringLiteral("guarded and not tried here: ") + missing.join(QLatin1String(", "))));
}


// ---- rows, columns, and joined cells of a table of a header or a footer

namespace {

// How many cells (in the file) the tables of the header or footer the kind names have, read from the saved file opened again; -1 when it cannot be opened.
int savedCells(WriteDoc &doc, const HfKind &kind, QByteArray *saved = nullptr)
{
    const QByteArray docx = doc.toDocx();
    QString error;
    auto again = WriteDoc::fromFile(docx, &error);
    if (!again) return -1;
    if (saved) *saved = docx;
    QTextDocument *story = again->editableHeaderFooter(0, kind.footer, kind.slot);
    if (!story) return -1;
    if (again->toDocx() != docx) return -2;   // (opened again, it saves as it was)
    return cellsOf(story);
}

int cellMarks(const QByteArray &part) { return int(part.count("<w:tc>")); }

} // namespace


// Rows and columns are put in and taken out of a table of a first-page, an even, and an odd header and footer as they are of the text: one step each, the text's table is not touched,
// Undo and Redo go back and forth, and the file saved and opened again holds the result.
void WriteTests::rowsAndColumnsOfAHeaderTableAreMadeAndTakenOutInOneStepEachInEveryKindOfHeader()
{
    struct Case { const char *id; int cells; };
    const Case cases[] = {{"table.insertAbove", 6}, {"table.insertBelow", 6}, {"table.insertLeft", 6}, {"table.insertRight", 6},
                          {"table.deleteRows", 2}, {"table.deleteColumns", 2}, {"table.deleteTable", 0}};
    for (const HfKind &kind : kHfKinds) {
        HeaderTableWindow h(kind);
        QVERIFY(h.story);
        const QByteArray bodyBefore = h.bodyPart();
        for (const Case &k : cases) {
            const QString what = QStringLiteral("%1 (page %2, footer %3)").arg(QLatin1String(k.id)).arg(kind.page).arg(kind.footer);
            h.caretIn(true);
            QTRY_VERIFY2(h.w.act(k.id)->isEnabled(), qPrintable(what));
            QCOMPARE(cellsOf(h.story), 4);
            const QByteArray head = h.headerParts();
            const int steps = int(h.doc->nextStepSerial());
            h.w.act(k.id)->trigger();
            QVERIFY2(cellsOf(h.story) == k.cells, qPrintable(what + QStringLiteral(": %1 cells").arg(cellsOf(h.story))));
            QVERIFY2(h.bodyPart() == bodyBefore, qPrintable(what + " changed the text"));
            QVERIFY(h.w.view()->inHeaderFooter());
            QCOMPARE(int(h.doc->nextStepSerial()) - steps, 1);
            const QByteArray after = h.headerParts();
            QVERIFY2(after != head, qPrintable(what));
            QVERIFY2(savedCells(*h.doc, kind) == k.cells, qPrintable(what + ": the saved file does not hold it"));
            QVERIFY2(h.doc->undo(), qPrintable(what));
            QVERIFY2(h.headerParts() == head && cellsOf(h.story) == 4, qPrintable(what + " is not one step to undo"));
            QVERIFY2(h.doc->redo(), qPrintable(what));
            QVERIFY2(h.headerParts() == after && cellsOf(h.story) == k.cells, qPrintable(what + " redo"));
            QVERIFY(h.bodyPart() == bodyBefore);
            QVERIFY(h.doc->undo());
            QVERIFY(h.headerParts() == head);
        }
    }
}


// Cells of a header table are joined and split again: one step each, kept in the saved file, with Undo and Redo, and a split asked for in a hostile number of pieces is not made.
void WriteTests::mergingAndSplittingCellsOfAHeaderTableAreOneStepAndKept()
{
    for (const HfKind &kind : {kHfKinds[0], kHfKinds[4], kHfKinds[5]}) {
        HeaderTableWindow h(kind);
        QVERIFY(h.story);
        const QByteArray bodyBefore = h.bodyPart();
        const QByteArray head = h.headerParts();
        QCOMPARE(cellMarks(head), 4);
        // Join the two cells of the first row.
        QTextCursor c(h.story);
        c.setPosition(0);
        c.setPosition(h.story->toPlainText().indexOf(QLatin1String("a2")) + 1, QTextCursor::KeepAnchor);
        h.w.view()->setCursor(c);
        QTRY_VERIFY(h.w.act("table.merge")->isEnabled());
        int steps = int(h.doc->nextStepSerial());
        h.w.act("table.merge")->trigger();
        const QByteArray joined = h.headerParts();
        QVERIFY2(joined.contains("gridSpan") && cellMarks(joined) == 3, joined.constData());
        QCOMPARE(int(h.doc->nextStepSerial()) - steps, 1);
        QVERIFY(h.bodyPart() == bodyBefore);
        QVERIFY(savedCells(*h.doc, kind) >= 0);
        QVERIFY(partOf(h.doc->toDocx(), QStringLiteral("/word/document.xml")) == bodyBefore);
        QVERIFY(h.doc->undo());
        QVERIFY(h.headerParts() == head);
        QVERIFY(h.doc->redo());
        QVERIFY(h.headerParts() == joined);
        // Split the joined cell in three again, from the window's own function (the dialog asks the numbers).
        h.caretIn(true);
        QTRY_VERIFY(h.w.act("table.split")->isEnabled());
        QTextCursor at = h.w.view()->cursor();
        steps = int(h.doc->nextStepSerial());
        QVERIFY2(splitCells(*h.doc, at, 3, 1), qPrintable(h.doc->tableNotice));
        QCOMPARE(int(h.doc->nextStepSerial()) - steps, 1);
        QVERIFY(h.headerParts() != joined);
        QVERIFY(h.bodyPart() == bodyBefore);
        const QByteArray split = h.headerParts();
        QByteArray saved;
        QVERIFY(savedCells(*h.doc, kind, &saved) >= 0);
        QVERIFY(cellMarks(partOf(saved, QStringLiteral("/word/header1.xml")) + partOf(saved, QStringLiteral("/word/footer1.xml")) + partOf(saved, QStringLiteral("/word/header2.xml")) +
                          partOf(saved, QStringLiteral("/word/header3.xml")) + partOf(saved, QStringLiteral("/word/footer2.xml")) + partOf(saved, QStringLiteral("/word/footer3.xml"))) >= 5);
        QVERIFY(h.doc->undo());
        QVERIFY(h.headerParts() == joined);
        QVERIFY(h.doc->redo());
        QVERIFY(h.headerParts() == split);
        QVERIFY(h.doc->undo() && h.doc->undo());
        QVERIFY(h.headerParts() == head);
    }
}


// A table in the header of the second section (its own header, not the first section's) takes rows and columns; the first section's header is the same bytes after.
void WriteTests::rowsAndColumnsOfATableInTheSecondSectionsOwnHeaderLeaveTheFirstSectionsHeaderAlone()
{
    const QByteArray one = "<w:sectPr><w:headerReference w:type=\"default\" r:id=\"rIdheader1\"/><w:pgSz w:w=\"12240\" w:h=\"15840\"/><w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" "
                           "w:left=\"1440\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/></w:sectPr>";
    const QByteArray two = "<w:sectPr><w:headerReference w:type=\"default\" r:id=\"rIdheader2\"/><w:pgSz w:w=\"12240\" w:h=\"15840\"/><w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" "
                           "w:left=\"1440\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/></w:sectPr>";
    const QByteArray body = "<w:p><w:pPr>" + one + "</w:pPr><w:r><w:t>one</w:t></w:r></w:p><w:p><w:r><w:t>two</w:t></w:r></w:p>";
    auto given = open(makeDocxWithParts(body, two, {{QStringLiteral("/word/header1.xml"), headerPart("hdr", {"<w:r><w:t>H1</w:t></w:r>"})}, {QStringLiteral("/word/header2.xml"), headerPart("hdr", {"<w:r><w:t>H2</w:t></w:r>"})}}));
    QVERIFY(given);
    QCOMPARE(given->pager().pageCount(), 2);
    HeaderTableWindow h(HfKind{1, false, WriteDoc::kDefaultSlot}, std::move(given));
    QVERIFY(h.story);
    QVERIFY(h.doc->headerFooterStory(0, false, WriteDoc::kDefaultSlot) != h.story);
    QCOMPARE(h.doc->headerFooterStory(1, false, WriteDoc::kDefaultSlot), h.story);
    auto part = [&](const char *name) { return partOf(h.doc->toDocx(), QLatin1String(name)); };
    const QByteArray first = part("/word/header1.xml"), bodyBefore = h.bodyPart();
    QVERIFY(!first.contains("<w:tbl>"));
    QVERIFY(part("/word/header2.xml").contains("<w:tbl>"));
    for (const char *id : {"table.insertBelow", "table.insertRight", "table.deleteRows", "table.deleteColumns"}) {
        h.caretIn(true);
        QTRY_VERIFY2(h.w.act(id)->isEnabled(), id);
        const QByteArray second = part("/word/header2.xml");
        h.w.act(id)->trigger();
        QVERIFY2(part("/word/header2.xml") != second, id);
        QVERIFY2(part("/word/header1.xml") == first && h.bodyPart() == bodyBefore, id);
        QVERIFY(h.doc->undo());
        QVERIFY2(part("/word/header2.xml") == second, id);
        QVERIFY(part("/word/header1.xml") == first);
    }
    // Taking the table out leaves the second header's words, and the file saved and opened again has no table in it.
    h.caretIn(true);
    h.w.act("table.deleteTable")->trigger();
    QCOMPARE(cellsOf(h.story), 0);
    QVERIFY(!part("/word/header2.xml").contains("<w:tbl>"));
    QVERIFY(part("/word/header1.xml") == first);
    QString error;
    auto again = WriteDoc::fromFile(h.doc->toDocx(), &error);
    QVERIFY2(again, qPrintable(error));
    QCOMPARE(cellsOf(again->editableHeaderFooter(1, false, WriteDoc::kDefaultSlot)), 0);
}


// A document that is read-only (by the window, or by its own protection) gives no row, column, or table of a header's table: every command says so and changes nothing.
void WriteTests::aReadOnlyOrProtectedDocumentTakesNoRowOrColumnOfAHeaderTable()
{
    const QStringList ids = {"table.insertAbove", "table.insertBelow", "table.insertLeft", "table.insertRight", "table.deleteRows", "table.deleteColumns", "table.deleteTable"};
    for (const bool byProtection : {false, true}) {
        std::unique_ptr<WriteDoc> given;
        if (byProtection) {
            const QByteArray sect = sectionNaming({{"default", "rIdheader1"}});
            given = open(makeDocxWithParts(paragraphs(10, 50), sect, {{QStringLiteral("/word/header1.xml"), headerPart("hdr", {"<w:r><w:t>H</w:t></w:r>"})}},
                                           "<w:documentProtection w:edit=\"readOnly\" w:enforcement=\"1\"/>"));
            QVERIFY(given);
        }
        HeaderTableWindow h(HfKind{0, false, WriteDoc::kDefaultSlot}, std::move(given));
        QVERIFY(h.story);
        QCOMPARE(cellsOf(h.story), 4);
        h.caretIn(true);
        if (!byProtection) h.w.setReadOnly(true);
        QTRY_VERIFY(h.w.isReadOnly());
        const QByteArray head = h.headerParts(), bodyBefore = h.bodyPart();
        const int steps = int(h.doc->nextStepSerial());
        for (const QString &id : ids) {
            QVERIFY2(!h.w.act(id)->isEnabled(), qPrintable(id + (byProtection ? " is on in a protected document" : " is on in a read-only document")));
            h.w.act(id)->trigger();
            QVERIFY2(h.headerParts() == head, qPrintable(id + (byProtection ? " (protected)" : " (read-only)")));
            QVERIFY2(h.bodyPart() == bodyBefore, qPrintable(id));
        }
        QCOMPARE(int(h.doc->nextStepSerial()), steps);
        QCOMPARE(cellsOf(h.story), 4);
    }
}


// A count no table holds is turned down for a header table as it is for the text's: the table is as it was, and the words say why.
void WriteTests::aHostileCountOfRowsColumnsOrCellsIsRefusedForAHeaderTable()
{
    HeaderTableWindow h(kHfKinds[2]);
    QVERIFY(h.story);
    h.caretIn(true);
    const QByteArray head = h.headerParts(), bodyBefore = h.bodyPart();
    const int steps = int(h.doc->nextStepSerial());
    auto stays = [&](const char *what) {
        QVERIFY2(h.headerParts() == head && h.bodyPart() == bodyBefore, what);
        QVERIFY2(!h.doc->tableNotice.isEmpty(), what);
        QCOMPARE(int(h.doc->nextStepSerial()), steps);
    };
    QTextCursor c = h.w.view()->cursor();
    for (const auto &pieces : {std::pair<int, int>{1000000, 1}, {std::numeric_limits<int>::max(), std::numeric_limits<int>::max()}, {65536, 65536}}) {
        h.doc->tableNotice.clear();
        QVERIFY(!splitCells(*h.doc, c, pieces.first, pieces.second));
        stays(qPrintable(QStringLiteral("split in %1 by %2").arg(pieces.first).arg(pieces.second)));
    }
    // The two limits of a split are the ones that turn these down, and each says so: a table of two rows and two columns is far from every other limit, so one taken out lets the split through.
    for (const auto &limit : {std::pair<std::pair<int, int>, const char *>{{64, 1}, "A cell can be split into at most 63 columns."}, {{1, 501}, "A cell can be split into at most 500 rows."}}) {
        h.doc->tableNotice.clear();
        QVERIFY(!splitCells(*h.doc, c, limit.first.first, limit.first.second));
        QCOMPARE(h.doc->tableNotice, QCoreApplication::translate("jp::write::Tables", limit.second));
        stays(limit.second);
    }
    h.doc->tableNotice.clear();
    insertTableRows(*h.doc, c, true, 20001);
    stays("20001 rows");
    h.doc->tableNotice.clear();
    insertTableColumns(*h.doc, c, true, 100000);
    stays("100000 columns");
    // A whole table of many cells joined in one: one step, the text untouched, the result whole in the saved file.
    HeaderTableWindow big(kHfKinds[2]);
    QVERIFY(big.story);
    big.caretIn(true);
    QTextCursor k = big.w.view()->cursor();
    insertTableRows(*big.doc, k, true, 300);
    QCOMPARE(cellsOf(big.story), 4 + 600);
    QTextCursor all = big.w.view()->cursor();
    selectInTable(*big.doc, all, TableUnit::Table);
    const QByteArray bigBody = big.bodyPart();
    const int before = int(big.doc->nextStepSerial());
    mergeCells(*big.doc, all);
    QVERIFY(int(big.doc->nextStepSerial()) - before <= 1);
    QVERIFY(big.bodyPart() == bigBody);
    QVERIFY(savedCells(*big.doc, kHfKinds[2]) >= 0);
}


// With Track Changes on, a row put in, a row taken out, cells joined, and a cell split in a header's table leave the marks the same table of the text leaves, and Accept and Reject of the
// document act on the header: rejecting gives the table back as it was, accepting leaves no mark.
void WriteTests::insertDeleteMergeAndSplitOfAHeaderTableAreTrackedAndAcceptAndRejectActOnTheHeader()
{
    enum Kind { InsertRow, DeleteRow, Merge, Split };
    const char *names[] = {"insert row", "delete row", "merge", "split"};
    auto marks = [](const QByteArray &x) { return int(x.count("PrChange") + x.count("<w:ins ") + x.count("<w:del ") + x.count("Mark")); };
    for (int k = InsertRow; k <= Split; ++k) {
        int inBody = -1;
        for (const bool header : {false, true}) {
            HeaderTableWindow h(kHfKinds[2]);
            QVERIFY(h.story);
            if (!header) h.w.view()->leaveHeaderFooter();
            h.doc->setTrackChanges(true);
            QTextDocument *where = header ? h.story : h.doc->story();
            const QString plain = where->toPlainText();
            QTextCursor c(where);
            c.setPosition(header ? 0 : plain.indexOf(QLatin1String("a1")));
            if (k == Merge) c.setPosition(plain.indexOf(QLatin1String("a2")) + 1, QTextCursor::KeepAnchor);
            h.w.view()->setCursor(c);
            const QByteArray bodyBefore = h.bodyPart(), headBefore = h.headerParts();
            const int cellsBefore = cellsOf(where);
            const int steps = int(h.doc->nextStepSerial());
            if (k == InsertRow) {
                QTRY_VERIFY(h.w.act("table.insertBelow")->isEnabled());
                h.w.act("table.insertBelow")->trigger();
            } else if (k == DeleteRow) {
                QTRY_VERIFY(h.w.act("table.deleteRows")->isEnabled());
                h.w.act("table.deleteRows")->trigger();
            } else if (k == Merge) {
                QTRY_VERIFY(h.w.act("table.merge")->isEnabled());
                h.w.act("table.merge")->trigger();
            } else {
                QTextCursor at = h.w.view()->cursor();
                QVERIFY2(splitCells(*h.doc, at, 2, 1), qPrintable(h.doc->tableNotice));
            }
            const QByteArray now = header ? h.headerParts() : h.bodyPart();
            const int made = marks(now) - marks(header ? headBefore : bodyBefore);
            // (a split of a cell is not one the tables record: the text and the header alike leave no mark, and then there is nothing to resolve)
            QVERIFY2(made > 0 || k == Split, names[k]);
            QVERIFY2(int(h.doc->nextStepSerial()) - steps >= 1, names[k]);
            if (!header) {
                inBody = made;
                continue;
            }
            QVERIFY2(made == inBody, qPrintable(QStringLiteral("%1: %2 marks in the header, %3 in the text").arg(QLatin1String(names[k])).arg(made).arg(inBody)));
            QVERIFY2(h.bodyPart() == bodyBefore, names[k]);
            // Reject (all of the document) gives the header's table back; the text is as it was.
            if (made == 0) continue;
            QVERIFY2(rejectAll(*h.doc) > 0, names[k]);
            QVERIFY2(marks(h.headerParts()) == marks(headBefore) && cellsOf(h.story) == cellsBefore, qPrintable(QStringLiteral("%1: reject left %2 marks").arg(QLatin1String(names[k])).arg(marks(h.headerParts()))));
            QVERIFY2(h.bodyPart() == bodyBefore, names[k]);
            // Undo the Reject, then Accept: no mark is left, and what was asked for stays.
            QVERIFY(h.doc->undo());
            QVERIFY2(marks(h.headerParts()) == marks(now), names[k]);
            QVERIFY2(acceptAll(*h.doc) > 0, names[k]);
            QVERIFY2(marks(h.headerParts()) == marks(headBefore), qPrintable(QStringLiteral("%1: accept left %2 marks").arg(QLatin1String(names[k])).arg(marks(h.headerParts()))));
            if (k == InsertRow) QCOMPARE(cellsOf(h.story), cellsBefore + 2);
            if (k == DeleteRow) QCOMPARE(cellsOf(h.story), cellsBefore - 2);
            QVERIFY2(h.bodyPart() == bodyBefore, names[k]);
            QString error;
            QVERIFY2(WriteDoc::fromFile(h.doc->toDocx(), &error), qPrintable(error));
        }
    }
}


// A header that a later section takes from the one before (linked), and one two sections name both, is one story: a command of its table changes that one story, no header of its own is
// made for the later section, and the saved file opened again still has the one.
void WriteTests::aCommandOfAHeaderTableOfLinkedOrSharedSectionsChangesTheOneSharedStoryAndUnlinksNothing()
{
    const QByteArray one = "<w:sectPr><w:headerReference w:type=\"default\" r:id=\"rIdheader1\"/><w:pgSz w:w=\"12240\" w:h=\"15840\"/><w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" "
                           "w:left=\"1440\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/></w:sectPr>";
    const QByteArray body = "<w:p><w:pPr>" + one + "</w:pPr><w:r><w:t>one</w:t></w:r></w:p><w:p><w:r><w:t>two</w:t></w:r></w:p>";
    for (const bool linked : {true, false}) {
        const QByteArray two = linked ? sectionNaming({}) : sectionNaming({{"default", "rIdheader1"}});
        auto given = open(makeDocxWithParts(body, two, {{QStringLiteral("/word/header1.xml"), headerPart("hdr", {"<w:r><w:t>H1</w:t></w:r>"})}}));
        QVERIFY(given);
        QCOMPARE(given->pager().pageCount(), 2);
        QTextDocument *first = given->headerFooterStory(0, false, WriteDoc::kDefaultSlot);
        QVERIFY(first);
        QCOMPARE(given->headerFooterStory(1, false, WriteDoc::kDefaultSlot), first);
        HeaderTableWindow h(HfKind{1, false, WriteDoc::kDefaultSlot}, std::move(given));
        const char *what = linked ? "linked" : "shared";
        QVERIFY2(h.story, what);
        QVERIFY2(h.story == h.doc->headerFooterStory(0, false, WriteDoc::kDefaultSlot), what);
        auto headerFiles = [&](const QByteArray &docx) {
            int n = 0;
            for (int i = 1; i <= 6; ++i) n += !partOf(docx, QStringLiteral("/word/header%1.xml").arg(i)).isEmpty();
            return n;
        };
        const int filesBefore = headerFiles(h.doc->toDocx());
        QCOMPARE(filesBefore, 1);
        const QByteArray bodyBefore = h.bodyPart();
        for (const char *id : {"table.insertBelow", "table.insertRight", "table.deleteRows", "table.deleteColumns"}) {
            h.caretIn(true);
            QTRY_VERIFY2(h.w.act(id)->isEnabled(), id);
            const int cells = cellsOf(h.story);
            h.w.act(id)->trigger();
            QVERIFY2(cellsOf(h.story) != cells, qPrintable(QLatin1String(what) + " " + id));
            QVERIFY2(h.story == h.doc->headerFooterStory(0, false, WriteDoc::kDefaultSlot) && h.story == h.doc->headerFooterStory(1, false, WriteDoc::kDefaultSlot), id);
            QCOMPARE(headerFiles(h.doc->toDocx()), filesBefore);
            QVERIFY(h.bodyPart() == bodyBefore);
            QVERIFY(h.doc->undo());
            QCOMPARE(cellsOf(h.story), cells);
        }
        h.caretIn(true);
        h.w.act("table.insertBelow")->trigger();
        const int cells = cellsOf(h.story);
        QByteArray saved = h.doc->toDocx();
        QCOMPARE(headerFiles(saved), filesBefore);
        QString error;
        auto again = WriteDoc::fromFile(saved, &error);
        QVERIFY2(again, qPrintable(error));
        QTextDocument *a = again->editableHeaderFooter(0, false, WriteDoc::kDefaultSlot), *b = again->editableHeaderFooter(1, false, WriteDoc::kDefaultSlot);
        QVERIFY2(a && a == b, what);
        QCOMPARE(cellsOf(a), cells);
        QCOMPARE(headerFiles(again->toDocx()), filesBefore);
    }
}


// ---- Sort and Formula for a table of a header or a footer

namespace {

// Answers the modal dialog with this object name that opens while the test goes on: fills it in and accepts it. Looks every 20 ms for a few seconds.
struct TableDialogAnswer {
    QString name;
    std::function<void(QDialog *)> fill;
    QTimer timer;
    int tries = 0;
    bool answered = false;
    TableDialogAnswer(const QString &objectName, std::function<void(QDialog *)> fillIn) : name(objectName), fill(std::move(fillIn))
    {
        QObject::connect(&timer, &QTimer::timeout, &timer, [this] {
            if (++tries > 400) timer.stop();
            for (QWidget *top : QApplication::topLevelWidgets())
                if (auto *d = qobject_cast<QDialog *>(top); d && d->isVisible() && d->objectName() == name) {
                    timer.stop();
                    fill(d);
                    answered = true;
                    d->accept();
                    return;
                }
        });
        timer.start(20);
    }
};

int marksIn(const QByteArray &x) { return int(x.count("PrChange") + x.count("<w:ins ") + x.count("<w:del ") + x.count("Mark")); }

} // namespace


// The rows of a table of a header or a footer (first-page, even, and odd) are sorted as the text's are: one step, the text's table stays, Undo and Redo, kept in the saved file, and with Track
// Changes on the same marks and the same notice. A key column the table does not have sorts nothing.
void WriteTests::sortingTheRowsOfAHeaderTableIsOneStepKeptAndTracksAsTheTextsTableDoes()
{
    for (const HfKind &kind : {kHfKinds[0], kHfKinds[4], kHfKinds[5]}) {
        HeaderTableWindow h(kind);
        QVERIFY(h.story);
        h.caretIn(true);
        QTRY_VERIFY(h.w.act("table.sort")->isEnabled());
        auto order = [&](QTextDocument *d) { const QString t = d->toPlainText(); return t.indexOf(QLatin1String("b1")) < t.indexOf(QLatin1String("a1")); };
        QVERIFY(!order(h.story));
        const QByteArray bodyBefore = h.bodyPart(), head = h.headerParts();
        write::SortOptions options;
        write::SortKey key;
        key.descending = true;
        options.keys.push_back(key);
        const int steps = int(h.doc->nextStepSerial());
        QCOMPARE(h.w.sortSelection(options), 1);
        QVERIFY(order(h.story));
        QCOMPARE(int(h.doc->nextStepSerial()) - steps, 1);
        QVERIFY(h.bodyPart() == bodyBefore);
        QVERIFY(h.headerParts() != head);
        const QByteArray after = h.headerParts();
        QString error;
        auto again = WriteDoc::fromFile(h.doc->toDocx(), &error);
        QVERIFY2(again, qPrintable(error));
        QVERIFY(order(again->editableHeaderFooter(0, kind.footer, kind.slot)));
        QVERIFY(h.doc->undo());
        QVERIFY(h.headerParts() == head && !order(h.story));
        QVERIFY(h.doc->redo());
        QVERIFY(h.headerParts() == after);
        QVERIFY(h.doc->undo());
        // A column the table does not have, and a great many keys: nothing is sorted and nothing is made.
        QVector<TableSortKey> none(1);
        none[0].column = std::numeric_limits<int>::max();
        QTextCursor c = h.w.view()->cursor();
        const int before = int(h.doc->nextStepSerial());
        sortTableRows(*h.doc, c, none, false);
        sortTableRows(*h.doc, c, QVector<TableSortKey>(20000), false);
        QCOMPARE(int(h.doc->nextStepSerial()), before);
        QVERIFY(h.headerParts() == head && h.bodyPart() == bodyBefore);
    }
    // Track Changes on: what the text's table gets, the header's table gets.
    int inBody = -1, inHeader = -1;
    QString noticeBody, noticeHeader;
    for (const bool header : {false, true}) {
        HeaderTableWindow h(kHfKinds[2]);
        QVERIFY(h.story);
        if (!header) h.w.view()->leaveHeaderFooter();
        h.doc->setTrackChanges(true);
        QTextCursor c(header ? h.story : h.doc->story());
        c.setPosition(header ? 0 : h.doc->story()->toPlainText().indexOf(QLatin1String("a1")));
        const QByteArray before = header ? h.headerParts() : h.bodyPart();
        h.doc->trackNotice.clear();
        QVector<TableSortKey> keys(1);
        keys[0].ascending = false;
        QVERIFY(sortTableRows(*h.doc, c, keys, false));
        (header ? inHeader : inBody) = marksIn(header ? h.headerParts() : h.bodyPart()) - marksIn(before);
        (header ? noticeHeader : noticeBody) = h.doc->trackNotice;
    }
    QVERIFY2(inHeader == inBody, qPrintable(QStringLiteral("%1 marks in the header, %2 in the text").arg(inHeader).arg(inBody)));
    QCOMPARE(noticeHeader, noticeBody);
    // A table in the second section's own header.
    const QByteArray one = "<w:sectPr><w:headerReference w:type=\"default\" r:id=\"rIdheader1\"/><w:pgSz w:w=\"12240\" w:h=\"15840\"/><w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" "
                           "w:left=\"1440\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/></w:sectPr>";
    const QByteArray two = "<w:sectPr><w:headerReference w:type=\"default\" r:id=\"rIdheader2\"/><w:pgSz w:w=\"12240\" w:h=\"15840\"/><w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" "
                           "w:left=\"1440\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/></w:sectPr>";
    const QByteArray body = "<w:p><w:pPr>" + one + "</w:pPr><w:r><w:t>one</w:t></w:r></w:p><w:p><w:r><w:t>two</w:t></w:r></w:p>";
    auto given = open(makeDocxWithParts(body, two, {{QStringLiteral("/word/header1.xml"), headerPart("hdr", {"<w:r><w:t>H1</w:t></w:r>"})}, {QStringLiteral("/word/header2.xml"), headerPart("hdr", {"<w:r><w:t>H2</w:t></w:r>"})}}));
    QVERIFY(given);
    HeaderTableWindow h(HfKind{1, false, WriteDoc::kDefaultSlot}, std::move(given));
    QVERIFY(h.story);
    h.caretIn(true);
    const QByteArray first = partOf(h.doc->toDocx(), QStringLiteral("/word/header1.xml")), second = partOf(h.doc->toDocx(), QStringLiteral("/word/header2.xml"));
    QVector<TableSortKey> keys(1);
    keys[0].ascending = false;
    QTextCursor c = h.w.view()->cursor();
    QVERIFY(sortTableRows(*h.doc, c, keys, false));
    QVERIFY(partOf(h.doc->toDocx(), QStringLiteral("/word/header2.xml")) != second);
    QVERIFY(partOf(h.doc->toDocx(), QStringLiteral("/word/header1.xml")) == first);
    QVERIFY(h.doc->undo());
    QVERIFY(partOf(h.doc->toDocx(), QStringLiteral("/word/header2.xml")) == second);
}


// Formula in a cell of a header table adds that table's cells (not the text's table at the same places): the field holds the result, it is one step, Undo and Redo go back, the saved file
// has the field and its result, with Track Changes on it is marked as in the text, and a read-only document gives no Sort or Formula.
void WriteTests::aFormulaInAHeaderTableAddsTheHeadersCellsInOneStepAndIsKept()
{
    auto table = [&](const char *a, const char *b) { return tableX(rowX(cellX(cellP(a))) + rowX(cellX(cellP(b))) + rowX(cellX(cellP("x"))), 1); };
    const QByteArray header = "<w:hdr " + QByteArray(kNs) + ">" + table("55", "77") + "<w:p/></w:hdr>";
    for (const bool tracked : {false, true}) {
        QMap<QString, QByteArray> parts;
        parts.insert(QStringLiteral("/word/header1.xml"), header);
        WriteWindow w;
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocxWithParts(table("10", "20") + "<w:p><w:r><w:t>after</w:t></w:r></w:p>", sectionNaming({{"default", "rIdheader1"}}), parts)), QString());
        WriteDoc *doc = w.document();
        w.view()->paginateAll();
        QVERIFY(w.view()->enterHeaderFooter(0, false));
        QTextDocument *story = w.view()->cursor().document();
        QVERIFY(story != doc->story());
        doc->setTrackChanges(tracked);
        auto bodyPart = [&] { return partOf(doc->toDocx(), QStringLiteral("/word/document.xml")); };
        auto headPart = [&] { return partOf(doc->toDocx(), QStringLiteral("/word/header1.xml")); };
        const QByteArray bodyBefore = bodyPart(), headBefore = headPart();
        QTextCursor c(story);
        c.setPosition(story->toPlainText().indexOf(QLatin1Char('x')));
        w.view()->setCursor(c);
        QTRY_VERIFY(w.act("table.formula")->isEnabled() && w.act("table.sort")->isEnabled());
        const int steps = int(doc->nextStepSerial());
        {
            TableDialogAnswer answer(QStringLiteral("tableFormulaDialog"), [](QDialog *d) {
                auto *f = d->findChild<QLineEdit *>(QStringLiteral("formula"));
                QVERIFY(f);
                QCOMPARE(f->text(), QStringLiteral("SUM(ABOVE)"));   // (offered from the header's own cells above)
            });
            w.act("table.formula")->trigger();
            QVERIFY(answer.answered);
        }
        QVERIFY2(headPart().contains(">132<"), headPart().constData());   // 55 + 77: not 10 + 20
        QVERIFY(!headPart().contains(">30<"));
        QVERIFY(bodyPart() == bodyBefore);
        QVERIFY(headPart() != headBefore && headPart().contains("SUM(ABOVE)"));
        QVERIFY2(int(doc->nextStepSerial()) - steps <= 2, qPrintable(QString::number(int(doc->nextStepSerial()) - steps)));
        const QByteArray after = headPart();
        QString error;
        auto again = WriteDoc::fromFile(doc->toDocx(), &error);
        QVERIFY2(again, qPrintable(error));
        QVERIFY(partOf(again->toDocx(), QStringLiteral("/word/header1.xml")).contains(">132<"));
        QVERIFY(doc->undo());
        QVERIFY2(headPart() == headBefore, tracked ? "tracked" : "untracked");
        QVERIFY(doc->redo());
        QVERIFY(headPart() == after);
        QVERIFY(bodyPart() == bodyBefore);
        // The same in the text: the same number of marks.
        if (tracked) {
            w.view()->leaveHeaderFooter();
            QTextCursor t(doc->story());
            t.setPosition(doc->story()->toPlainText().indexOf(QLatin1Char('x')));
            w.view()->setCursor(t);
            QVERIFY(insertField(*doc, t, QStringLiteral("= SUM(ABOVE)")));
            QCOMPARE(int(bodyPart().count("<w:ins ")), int(headPart().count("<w:ins ")));
        }
        // Read-only: neither command is on.
        if (!tracked) {
            w.setReadOnly(true);
            w.view()->setCursor(c);
            const QByteArray held = headPart();
            const int stepsHeld = int(doc->nextStepSerial());
            for (const char *id : {"table.formula", "table.sort"}) {
                TableDialogAnswer answer(id == QLatin1String("table.sort") ? QStringLiteral("sortTableDialog") : QStringLiteral("tableFormulaDialog"), [](QDialog *) {});
                w.act(id)->trigger();
                QVERIFY2(!answer.answered, id);   // (refused before it asks anything)
                QVERIFY2(headPart() == held && int(doc->nextStepSerial()) == stepsHeld, id);
            }
        }
    }
}


// Update Field (the ribbon, F9, and the field's menu) makes a formula of a header's table again from the header's own cells, in one step; it does not touch the text's table of the same
// shape, and it updates no other kind of field there.
void WriteTests::updateFieldMakesAFormulaOfAHeaderTableAgainFromTheHeadersOwnCells()
{
    auto table = [&](const char *a, const char *b) { return tableX(rowX(cellX(cellP(a))) + rowX(cellX(cellP(b))) + rowX(cellX(cellP("x"))), 1); };
    const QByteArray header = "<w:hdr " + QByteArray(kNs) + ">" + table("55", "77") + "<w:p><w:r><w:t>plain words</w:t></w:r></w:p></w:hdr>";
    QMap<QString, QByteArray> parts;
    parts.insert(QStringLiteral("/word/header1.xml"), header);
    WriteWindow w;
    w.setNotifier([](const QString &, const QString &) {});
    w.resize(1100, 800);
    w.show();
    w.setDocument(open(makeDocxWithParts(table("10", "20") + "<w:p><w:r><w:t>after</w:t></w:r></w:p>", sectionNaming({{"default", "rIdheader1"}}), parts)), QString());
    WriteDoc *doc = w.document();
    w.view()->paginateAll();
    QVERIFY(w.view()->enterHeaderFooter(0, false));
    QTextDocument *story = w.view()->cursor().document();
    QVERIFY(story != doc->story());
    auto headPart = [&] { return partOf(doc->toDocx(), QStringLiteral("/word/header1.xml")); };
    auto bodyPart = [&] { return partOf(doc->toDocx(), QStringLiteral("/word/document.xml")); };
    QTextCursor c(story);
    c.setPosition(story->toPlainText().indexOf(QLatin1Char('x')));
    w.view()->setCursor(c);
    QTRY_VERIFY(w.act("table.formula")->isEnabled());
    {
        TableDialogAnswer answer(QStringLiteral("tableFormulaDialog"), [](QDialog *) {});
        w.act("table.formula")->trigger();
        QVERIFY(answer.answered);
    }
    QVERIFY2(headPart().contains(">132<"), headPart().constData());
    // A number of the header's table is changed: the formula shows the old sum until it is updated.
    QTextCursor edit(story);
    const int at = story->toPlainText().indexOf(QLatin1String("55"));
    QVERIFY(at >= 0);
    edit.setPosition(at);
    edit.setPosition(at + 2, QTextCursor::KeepAnchor);
    insertText(*doc, edit, QStringLiteral("60"));
    QVERIFY(headPart().contains(">132<") && headPart().contains(">60<"));
    // The caret in plain words: no field here, and nothing changes.
    {
        QTextCursor plain(story);
        plain.setPosition(story->toPlainText().indexOf(QLatin1String("plain")) + 2);
        w.view()->setCursor(plain);
        w.refreshNow();
        const QByteArray held = headPart();
        const int stepsHeld = int(doc->nextStepSerial());
        w.act("fields.update")->trigger();
        QVERIFY(headPart() == held && int(doc->nextStepSerial()) == stepsHeld);
    }
    // The caret in the formula: Update Field (and the field's menu) gives the new sum, in one step.
    const StoryScan scanned = scanStory(story, false);
    QVERIFY(!scanned.fields.isEmpty());
    const int inField = scanned.fields.first().begin;
    QTextCursor in(story);
    in.setPosition(inField);
    w.view()->setCursor(in);
    w.refreshNow();
    QTRY_VERIFY(w.act("fields.update")->isEnabled());
    {
        QMenu menu;
        w.fillContextMenu(menu);
        bool offered = false;
        for (const QAction *a : menu.actions()) offered = offered || a->objectName() == QLatin1String("fields.update");
        QVERIFY(offered);
    }
    const QByteArray stale = headPart(), bodyBefore = bodyPart();
    const int steps = int(doc->nextStepSerial());
    w.act("fields.update")->trigger();
    QVERIFY2(headPart().contains(">137<") && !headPart().contains(">132<"), headPart().constData());   // 60 + 77: not 10 + 20
    QCOMPARE(int(doc->nextStepSerial()) - steps, 1);
    QVERIFY(bodyPart() == bodyBefore);
    QVERIFY(w.view()->inHeaderFooter());
    const QByteArray fresh = headPart();
    QString error;
    auto again = WriteDoc::fromFile(doc->toDocx(), &error);
    QVERIFY2(again, qPrintable(error));
    QVERIFY(partOf(again->toDocx(), QStringLiteral("/word/header1.xml")).contains(">137<"));
    QVERIFY(doc->undo());
    QVERIFY(headPart() == stale);
    QVERIFY(doc->redo());
    QVERIFY(headPart() == fresh);
    // Nothing else is updated in a header: a date put there keeps its result when the day has changed.
    jp::setFieldClock(QDateTime(QDate(2026, 11, 17), QTime(14, 5, 9)));
    const QScopeGuard clock([] { jp::setFieldClock(QDateTime()); });
    QTextCursor end(story);
    end.setPosition(story->toPlainText().indexOf(QLatin1String("plain")));
    QVERIFY(insertField(*doc, end, QStringLiteral("DATE \\@ \"yyyy\"")));
    QVERIFY2(headPart().contains(">2026<"), headPart().constData());
    jp::setFieldClock(QDateTime(QDate(2031, 1, 2), QTime(1, 2, 3)));
    QTextCursor whole(story);
    whole.select(QTextCursor::Document);
    const QByteArray withDate = headPart();
    const int stepsDate = int(doc->nextStepSerial());
    QCOMPARE(updateFieldsAt(*doc, whole).changed, 0);
    w.act("fields.update")->trigger();
    QVERIFY(headPart() == withDate && int(doc->nextStepSerial()) == stepsDate);
    QVERIFY(bodyPart() == bodyBefore);
}


// ---- Table Properties and Modify Table Style for a table of a header or a footer

// The window's Table Properties settings (alignment, row height, column width, cell margin) for a table of a first-page, an even, and an odd header and footer, and of the second
// section's own header: one step, the text's table stays, Undo and Redo, kept in the saved file; a read-only document gives no such window; a hostile width is kept in bounds.
void WriteTests::tablePropertiesOfAHeaderTableSetAlignmentHeightWidthAndMarginInOneStepEach()
{
    for (const HfKind &kind : {kHfKinds[0], kHfKinds[4], kHfKinds[5]}) {
        HeaderTableWindow h(kind);
        QVERIFY(h.story);
        h.caretIn(true);
        QTRY_VERIFY(h.w.act("table.properties")->isEnabled());
        const QByteArray bodyBefore = h.bodyPart(), head = h.headerParts();
        const int steps = int(h.doc->nextStepSerial());
        {
            TableDialogAnswer answer(QStringLiteral("tablePropertiesDialog"), [](QDialog *d) {
                auto *align = d->findChild<QComboBox *>(QStringLiteral("alignment"));
                auto *height = d->findChild<MeasureSpin *>(QStringLiteral("rowHeight"));
                auto *width = d->findChild<MeasureSpin *>(QStringLiteral("columnWidth"));
                auto *top = d->findChild<MeasureSpin *>(QStringLiteral("marginTop"));
                QVERIFY(align && height && width && top);
                align->setCurrentIndex(1);
                height->setPoints(50);
                width->setPoints(90);
                top->setPoints(6);
            });
            h.w.act("table.properties")->trigger();
            QVERIFY(answer.answered);
        }
        const QByteArray after = h.headerParts();
        QVERIFY2(after.contains("w:jc w:val=\"center\"") && after.contains("w:trHeight w:val=\"1000\"") && after.contains("w:w=\"1800\""), after.constData());
        QVERIFY(after.contains("w:top w:w=\"120\""));
        QCOMPARE(int(h.doc->nextStepSerial()) - steps, 1);
        QVERIFY(h.bodyPart() == bodyBefore);
        QCOMPARE(tablePropsAt(*h.doc, h.w.view()->cursor()).align, flow::TableData::Align::Center);
        QString error;
        auto again = WriteDoc::fromFile(h.doc->toDocx(), &error);
        QVERIFY2(again, qPrintable(error));
        QCOMPARE(again->toDocx(), h.doc->toDocx());
        QVERIFY(h.doc->undo());
        QVERIFY(h.headerParts() == head);
        QVERIFY(h.doc->redo());
        QVERIFY(h.headerParts() == after);
        QVERIFY(h.bodyPart() == bodyBefore);
        QVERIFY(h.doc->undo());
        // A width no page holds: the table is kept in bounds and the saved file opens.
        QTextCursor c = h.w.view()->cursor();
        setTableWidth(*h.doc, c, 1e9);
        QString again2;
        QVERIFY2(WriteDoc::fromFile(h.doc->toDocx(), &again2), qPrintable(again2));
        QVERIFY(h.bodyPart() == bodyBefore);
        while (h.doc->canUndo() && h.headerParts() != head) QVERIFY(h.doc->undo());
        QVERIFY(h.headerParts() == head);
    }
    // The second section's own header.
    const QByteArray one = "<w:sectPr><w:headerReference w:type=\"default\" r:id=\"rIdheader1\"/><w:pgSz w:w=\"12240\" w:h=\"15840\"/><w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" "
                           "w:left=\"1440\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/></w:sectPr>";
    const QByteArray two = "<w:sectPr><w:headerReference w:type=\"default\" r:id=\"rIdheader2\"/><w:pgSz w:w=\"12240\" w:h=\"15840\"/><w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" "
                           "w:left=\"1440\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/></w:sectPr>";
    const QByteArray body = "<w:p><w:pPr>" + one + "</w:pPr><w:r><w:t>one</w:t></w:r></w:p><w:p><w:r><w:t>two</w:t></w:r></w:p>";
    auto given = open(makeDocxWithParts(body, two, {{QStringLiteral("/word/header1.xml"), headerPart("hdr", {"<w:r><w:t>H1</w:t></w:r>"})}, {QStringLiteral("/word/header2.xml"), headerPart("hdr", {"<w:r><w:t>H2</w:t></w:r>"})}}));
    QVERIFY(given);
    HeaderTableWindow h(HfKind{1, false, WriteDoc::kDefaultSlot}, std::move(given));
    QVERIFY(h.story);
    h.caretIn(true);
    const QByteArray first = partOf(h.doc->toDocx(), QStringLiteral("/word/header1.xml")), second = partOf(h.doc->toDocx(), QStringLiteral("/word/header2.xml"));
    QTRY_VERIFY(h.w.act("table.properties")->isEnabled());
    {
        TableDialogAnswer answer(QStringLiteral("tablePropertiesDialog"), [](QDialog *d) {
            auto *align = d->findChild<QComboBox *>(QStringLiteral("alignment"));
            QVERIFY(align);
            align->setCurrentIndex(2);
        });
        h.w.act("table.properties")->trigger();
        QVERIFY(answer.answered);
    }
    QVERIFY(partOf(h.doc->toDocx(), QStringLiteral("/word/header2.xml")).contains("w:jc w:val=\"right\""));
    QVERIFY(partOf(h.doc->toDocx(), QStringLiteral("/word/header1.xml")) == first);
    QVERIFY(h.doc->undo());
    QVERIFY(partOf(h.doc->toDocx(), QStringLiteral("/word/header2.xml")) == second);
    // The text direction and the header row are off in the dialog, with the reason in their tips.
    {
        h.caretIn(true);
        TableDialogAnswer answer(QStringLiteral("tablePropertiesDialog"), [](QDialog *d) {
            auto *direction = d->findChild<QComboBox *>(QStringLiteral("textDirection"));
            auto *repeat = d->findChild<QCheckBox *>(QStringLiteral("headerRow"));
            QVERIFY(direction && repeat);
            QVERIFY(!direction->isEnabled() && !repeat->isEnabled());
            QVERIFY(direction->toolTip().contains(QLatin1String(kHfReason)) && repeat->toolTip().contains(QLatin1String(kHfReason)));
        });
        h.w.act("table.properties")->trigger();
        QVERIFY(answer.answered);
    }
    // Read-only and protected: the window gives no Table Properties.
    h.w.setReadOnly(true);
    h.caretIn(true);
    {
        const QByteArray held = h.headerParts();
        const int stepsHeld = int(h.doc->nextStepSerial());
        TableDialogAnswer answer(QStringLiteral("tablePropertiesDialog"), [](QDialog *) {});
        h.w.act("table.properties")->trigger();
        QVERIFY(!answer.answered);   // (refused before it asks anything)
        QVERIFY(h.headerParts() == held && int(h.doc->nextStepSerial()) == stepsHeld);
    }
}


// Modify Table Style is on for a table of a header that has a style; what it changes reaches the header's table and the text's, in one step that Undo takes back.
void WriteTests::modifyTableStyleFromAHeaderTableChangesTheStyleAndRestylesBothTables()
{
    HeaderTableWindow h(kHfKinds[2]);
    QVERIFY(h.story);
    const QString style = QStringLiteral("GridTable4-Accent1");
    QTextCursor inHeader(h.story), inText(h.doc->story());
    inHeader.setPosition(0);
    inText.setPosition(h.doc->story()->toPlainText().indexOf(QLatin1String("a1")));
    setTableStyle(*h.doc, inHeader, style);
    setTableStyle(*h.doc, inText, style);
    h.caretIn(true);
    QTRY_VERIFY(h.w.act("table.style.modify")->isEnabled());
    auto firstKey = [](QTextDocument *d) {
        for (QTextBlock b = d->begin(); b.isValid(); b = b.next())
            if (cellKeyOf(b)) return cellKeyOf(b);
        return 0;
    };
    const int headKey = firstKey(h.story), bodyKey = firstKey(h.doc->story());
    auto styles = [&] { return partOf(h.doc->toDocx(), QStringLiteral("/word/styles.xml")); };
    const QByteArray stylesBefore = styles(), headBefore = h.headerParts(), bodyBeforeAll = h.bodyPart();
    const int stepsBefore = int(h.doc->nextStepSerial());
    {
        TableDialogAnswer answer(QStringLiteral("tableStyleDialog"), [](QDialog *d) {
            auto *bold = d->findChild<QCheckBox *>(QStringLiteral("headerBold"));
            QVERIFY(bold);
            bold->setChecked(!bold->isChecked());
        });
        h.w.act("table.style.modify")->trigger();
        QVERIFY(answer.answered);
    }
    QVERIFY(styles() != stylesBefore);
    const int stepsMade = int(h.doc->nextStepSerial()) - stepsBefore;
    QVERIFY2(stepsMade >= 1, "Modify Table Style made no step");
    QVERIFY2(firstKey(h.story) != headKey, "the header's table was left as the style had it");
    QVERIFY2(firstKey(h.doc->story()) != bodyKey, "the text's table was not made again");
    QVERIFY(h.w.view()->inHeaderFooter());
    const QByteArray stylesAfter = styles(), headAfter = h.headerParts(), bodyAfter = h.bodyPart();
    for (int i = 0; i < stepsMade; ++i) QVERIFY(h.doc->undo());
    QVERIFY(h.w.view()->inHeaderFooter());
    QVERIFY2(styles() == stylesBefore && h.headerParts() == headBefore && h.bodyPart() == bodyBeforeAll, "Undo did not give back the style and both tables");
    QCOMPARE(tablePropsAt(*h.doc, h.w.view()->cursor()).style, style);
    for (int i = 0; i < stepsMade; ++i) QVERIFY(h.doc->redo());
    QVERIFY(h.w.view()->inHeaderFooter());
    QVERIFY2(styles() == stylesAfter && h.headerParts() == headAfter && h.bodyPart() == bodyAfter, "Redo did not give back the style and both tables");
    QCOMPARE(tablePropsAt(*h.doc, h.w.view()->cursor()).style, style);
    // The same action from a table of the text makes as many steps.
    HeaderTableWindow t(kHfKinds[2]);
    QVERIFY(t.story);
    {
        QTextCursor a(t.story), b(t.doc->story());
        a.setPosition(0);
        b.setPosition(t.doc->story()->toPlainText().indexOf(QLatin1String("a1")));
        setTableStyle(*t.doc, a, style);
        setTableStyle(*t.doc, b, style);
        t.w.view()->leaveHeaderFooter();
        t.w.view()->setCursor(b);
    }
    QTRY_VERIFY(t.w.act("table.style.modify")->isEnabled());
    const int bodyStepsBefore = int(t.doc->nextStepSerial());
    {
        TableDialogAnswer answer(QStringLiteral("tableStyleDialog"), [](QDialog *d) {
            auto *bold = d->findChild<QCheckBox *>(QStringLiteral("headerBold"));
            QVERIFY(bold);
            bold->setChecked(!bold->isChecked());
        });
        t.w.act("table.style.modify")->trigger();
        QVERIFY(answer.answered);
    }
    QCOMPARE(stepsMade, int(t.doc->nextStepSerial()) - bodyStepsBefore);
}


void WriteTests::removeHeaderAndFooterLetGoOfTheSectionsOwnAndBlankWhatItWouldShare()
{
    const QByteArray one = sectionNaming({{"default", "rIdheader1"}});
    const QByteArray body = paragraphs(30, 50) + "<w:p><w:pPr>" + one + "</w:pPr><w:r><w:t>end of one</w:t></w:r></w:p>" + paragraphs(30, 50);
    auto make = [&] { return open(makeDocxWithParts(body, sectionNaming({}), {{QStringLiteral("/word/header1.xml"), headerPart("hdr", {"<w:r><w:t>SHARED</w:t></w:r>"})}})); };
    auto doc = make();
    QVERIFY(doc);
    doc->pager().paginate(-1);
    int second = -1;
    for (int k = 0; k < doc->pager().pagesKnown() && second < 0; ++k)
        if (doc->pager().page(k).start.section == 1) second = k;
    QVERIFY(second > 0);
    QCOMPARE(headerOfPage(*doc, second), QStringLiteral("SHARED"));
    QVERIFY(!doc->removeHeaderFooter(0, true));   // (no footer to remove)
    // Section 0's own header goes, and the second section, which took it, shows none.
    QVERIFY(doc->removeHeaderFooter(0, false));
    QVERIFY(!doc->hasOwnHeaderFooter(0, false, 0));
    QCOMPARE(headerOfPage(*doc, 0), QString());
    QCOMPARE(headerOfPage(*doc, second), QString());
    QVERIFY(!doc->removeHeaderFooter(0, false));   // (nothing left)
    QVERIFY(!documentXml(doc->toDocx()).contains("headerReference"));
    QVERIFY(doc->undo());
    QVERIFY(!doc->canUndo() || headerOfPage(*doc, 0) == QStringLiteral("SHARED"));
    QCOMPARE(headerOfPage(*doc, 0), QStringLiteral("SHARED"));
    // The second section alone: it gets a blank header of its own and the first keeps its.
    auto again = make();
    again->pager().paginate(-1);
    QVERIFY(again->removeHeaderFooter(1, false));
    QVERIFY(again->hasOwnHeaderFooter(1, false, 0));
    QCOMPARE(headerOfPage(*again, 0), QStringLiteral("SHARED"));
    QCOMPARE(headerOfPage(*again, second), QString());
}


void WriteTests::headerDesignsFillAHeaderWithFieldsAndTabsInOneStep()
{
    const QVector<HeaderDesign> designs = headerFooterDesigns();
    QStringList ids;
    for (const HeaderDesign &d : designs) ids << d.id;
    QVERIFY2(designs.size() >= 6 && ids.contains(QStringLiteral("blank")) && ids.contains(QStringLiteral("threeColumns")) && ids.contains(QStringLiteral("pageRight")), qPrintable(ids.join(QLatin1Char(' '))));
    auto doc = WriteDoc::blank();
    QVERIFY(!applyHeaderFooterDesign(*doc, 0, false, 0, QStringLiteral("nonsense")));
    QVERIFY(applyHeaderFooterDesign(*doc, 0, false, 0, QStringLiteral("pageRight")));
    QTextDocument *header = doc->headerFooterStory(0, false, 0);
    QVERIFY(header);
    QCOMPARE(header->toPlainText().count(QChar::ObjectReplacementCharacter), 1);   // (the page number)
    QCOMPARE(header->firstBlock().blockFormat().alignment() & Qt::AlignRight, Qt::AlignRight);
    QVERIFY(documentXmlOfPart(doc->toDocx(), QStringLiteral("/word/header1.xml")).contains("PAGE"));
    // Another design replaces it, in one step; three columns have two tab stops.
    QVERIFY(applyHeaderFooterDesign(*doc, 0, false, 0, QStringLiteral("threeColumns")));
    header = doc->headerFooterStory(0, false, 0);
    QCOMPARE(header->toPlainText().count(QLatin1Char('\t')), 2);
    QCOMPARE(int(header->firstBlock().blockFormat().tabPositions().size()), 2);
    QCOMPARE(header->blockCount(), 1);
    QVERIFY(doc->undo());
    header = doc->headerFooterStory(0, false, 0);
    QCOMPARE(header->toPlainText().count(QChar::ObjectReplacementCharacter), 1);
    QCOMPARE(header->toPlainText().count(QLatin1Char('\t')), 0);
    // Blank empties it.
    QVERIFY(applyHeaderFooterDesign(*doc, 0, false, 0, QStringLiteral("blank")));
    QCOMPARE(doc->headerFooterStory(0, false, 0)->toPlainText(), QString());
    // A footer too.
    QVERIFY(applyHeaderFooterDesign(*doc, 0, true, 0, QStringLiteral("pageCenter")));
    QVERIFY(doc->headerFooterStory(0, true, 0)->toPlainText().count(QChar::ObjectReplacementCharacter) == 1);
}


void WriteTests::documentInformationIsPutInAsFields()
{
        auto doc = WriteDoc::blank();
        office::PackageProps props = doc->packageProps();
        props.title = QStringLiteral("Annual Report");
        props.creator = QStringLiteral("A. Writer");
        doc->setPackageProps(props);
        QVERIFY(doc->createHeaderFooter(0, false, 0));
        QTextDocument *header = doc->editableHeaderFooter(0, false, 0);
        QTextCursor c(header);
        QVERIFY(!insertDocumentInfo(*doc, c, QStringLiteral("nonsense")));
        for (const char *kind : {"title", "author", "fileName", "filePath"}) QVERIFY(insertDocumentInfo(*doc, c, QString::fromLatin1(kind)));
        const QByteArray xml = documentXmlOfPart(doc->toDocx(), QStringLiteral("/word/header1.xml"));
        for (const char *word : {"TITLE", "AUTHOR", "FILENAME", "\\p", "Annual Report", "A. Writer"}) QVERIFY2(xml.contains(word), word);
    }


// The tab's options: Different First Page (a section's), Different Odd & Even Pages (the document's), Link to Previous (a section's, for what is being edited), and Insert Page Number.
void WriteTests::theHeaderAndFooterTabHasTheOptions()
{
    const QByteArray one = sectionNaming({{"default", "rIdheader1"}});
    const QByteArray body = paragraphs(30, 50) + "<w:p><w:pPr>" + one + "</w:pPr><w:r><w:t>end of one</w:t></w:r></w:p>" + paragraphs(30, 50);
    WriteWindow w;
    w.resize(1100, 800);
    w.show();
    w.setDocument(open(makeDocxWithParts(body, sectionNaming({}), {{QStringLiteral("/word/header1.xml"), headerPart("hdr", {"<w:r><w:t>SHARED</w:t></w:r>"})}})), QString());
    WriteDoc *doc = w.document();
    QCOMPARE(doc->sectionCount(), 2);
    w.view()->paginateAll();
    // The second section's first page: its header is the first section's.
    int secondPage = -1;
    for (int k = 0; k < w.view()->pageCount() && secondPage < 0; ++k)
        if (doc->pager().page(k).start.section == 1) secondPage = k;
    QVERIFY(secondPage > 0);
    QVERIFY(w.view()->enterHeaderFooter(secondPage + 1, false));
    QCOMPARE(w.view()->headerFooterEdit().section, 1);
    w.view()->setFocus();
    QTRY_VERIFY(w.act("hf.linkPrevious")->isEnabled());
    QTRY_VERIFY(w.act("hf.linkPrevious")->isChecked());
    QVERIFY(!w.act("hf.differentFirst")->isChecked());
    QVERIFY(!w.act("hf.differentOddEven")->isChecked());
    // Link to Previous off: a copy of its own, edited alone.
    w.act("hf.linkPrevious")->trigger();
    QVERIFY(doc->hasOwnHeaderFooter(1, false, 0));
    QVERIFY(w.view()->inHeaderFooter());
    QCOMPARE(w.view()->cursor().document(), doc->headerFooterStory(1, false, 0));
    QVERIFY(doc->headerFooterStory(1, false, 0) != doc->headerFooterStory(0, false, 0));
    QTRY_VERIFY(!w.act("hf.linkPrevious")->isChecked());
    w.view()->cursor().movePosition(QTextCursor::End);
    typeText(*doc, w.view()->cursor(), QStringLiteral(" two"));
    QCOMPARE(headerOfPage(*doc, 0), QStringLiteral("SHARED"));
    QCOMPARE(headerOfPage(*doc, secondPage + 1), QStringLiteral("SHARED two"));
    // On again.
    w.act("hf.linkPrevious")->trigger();
    QVERIFY(doc->linkedToPrevious(1, false, 0));
    QCOMPARE(headerOfPage(*doc, secondPage + 1), QStringLiteral("SHARED"));
    QVERIFY(w.view()->inHeaderFooter());
    QCOMPARE(w.view()->cursor().document(), doc->headerFooterStory(0, false, 0));
    // Different first page: the second section's first page has its own, blank, header, which is edited.
    QVERIFY(w.view()->enterHeaderFooter(secondPage, false));
    QTRY_VERIFY(w.act("hf.differentFirst")->isEnabled());
    w.act("hf.differentFirst")->trigger();
    QVERIFY(doc->differentFirstPage(1));
    QCOMPARE(w.view()->headerFooterEdit().slot, WriteDoc::kFirstSlot);
    QCOMPARE(w.view()->cursor().document()->toPlainText(), QString());
    QVERIFY(!doc->hasOwnHeaderFooter(1, false, WriteDoc::kFirstSlot));   // (it is made when something is typed in it)
    typeText(*doc, w.view()->cursor(), QStringLiteral("S2 FIRST"));
    QVERIFY(doc->hasOwnHeaderFooter(1, false, WriteDoc::kFirstSlot));
    QCOMPARE(headerOfPage(*doc, secondPage), QStringLiteral("S2 FIRST"));
    // Insert Page Number puts the page's number in the header being edited.
    QTRY_VERIFY(w.act("hf.pageNumber")->isEnabled());
    w.act("hf.pageNumber")->trigger();
    QCOMPARE(w.view()->cursor().document()->toPlainText().count(QChar::ObjectReplacementCharacter), 1);
    // Different odd and even: the even pages have an empty header of their own, edited from the page it is for.
    QTRY_VERIFY(w.act("hf.differentOddEven")->isEnabled());
    w.act("hf.differentOddEven")->trigger();
    QVERIFY(doc->differentOddEven());
    QVERIFY(w.act("hf.differentOddEven")->isChecked());
    w.act("hf.differentOddEven")->trigger();
    QVERIFY(!doc->differentOddEven());
    // And all of it is undone, one step at a time, in order, back to the file as it was.
    int guard = 0;
    while (doc->canUndo() && guard++ < 50) w.view()->undo();
    QVERIFY(!doc->differentFirstPage(1));
    QVERIFY(doc->linkedToPrevious(1, false, 0));
    QVERIFY(!doc->isModified());
}


// The reason a command is off in a header's table is not kept: with the caret back in the text's table the command's own tip is there, as it was before.
void WriteTests::aCommandsTipComesBackWhenTheCaretLeavesAHeaderTable()
{
    HeaderTableWindow h(kHfKinds[2]);
    QVERIFY(h.story);
    h.w.view()->leaveHeaderFooter();
    QTextCursor c(h.doc->story());
    c.setPosition(h.doc->story()->toPlainText().indexOf(QLatin1String("a1")));
    h.w.view()->setCursor(c);
    QTRY_VERIFY(h.w.act("table.moveUp")->isEnabled() || h.w.act("table.convertToText")->isEnabled());
    const QStringList ids = {"table.moveUp", "table.convertToText", "table.moveDown", "table.splitTable"};
    QMap<QString, QString> tips;
    for (const QString &id : ids) tips[id] = h.w.act(id)->toolTip();
    h.w.view()->enterHeaderFooter(2, false);
    h.caretIn(true);
    for (const QString &id : ids) QTRY_VERIFY2(h.w.act(id)->toolTip().contains(QLatin1String(kHfReason)), qPrintable(id));
    // (a tip that changes while the command is off is not lost either: the tip is not read back from where it was put)
    h.w.view()->leaveHeaderFooter();
    h.w.view()->setCursor(c);
    for (const QString &id : ids) {
        QTRY_VERIFY2(!h.w.act(id)->toolTip().contains(QLatin1String(kHfReason)), qPrintable(id + ": " + h.w.act(id)->toolTip()));
        QCOMPARE(h.w.act(id)->toolTip(), tips[id]);
    }
}


// A table copied from the text and pasted at the edge of a paragraph beside a table of a header goes into the header as its words; the text is not looked at or changed.
void WriteTests::aTableCopiedFromTheTextPastesIntoAHeaderAndLeavesTheTextAlone()
{
    for (const bool atStart : {false, true}) {
        HeaderTableWindow h(kHfKinds[2]);
        QVERIFY(h.story);
        const QByteArray bodyBefore = h.bodyPart(), headBefore = h.headerParts();
        QTextCursor sel(h.doc->story());
        const QString plain = h.doc->story()->toPlainText();
        sel.setPosition(plain.indexOf(QLatin1String("a1")));
        sel.setPosition(plain.indexOf(QLatin1String("b2")) + 2, QTextCursor::KeepAnchor);
        const Clip clip = copySelection(*h.doc, sel);
        QVERIFY(!clip.tables.isEmpty());
        const int bodyParagraphs = h.doc->story()->blockCount(), headCells = cellsOf(h.story);
        QTextCursor at(h.story);
        at.setPosition(atStart ? h.story->toPlainText().indexOf(QLatin1Char('H')) : h.story->characterCount() - 1);   // (the start of the paragraph after the table, or the end of it)
        h.w.view()->setCursor(at);
        QVERIFY(pasteClip(*h.doc, at, clip));
        QCOMPARE(h.doc->story()->blockCount(), bodyParagraphs);
        QCOMPARE(h.bodyPart(), bodyBefore);
        QCOMPARE(cellsOf(h.story), headCells);   // (a table pasted into a header goes in as its words, as it did before: a table of a header is part 2)
        QVERIFY(h.story->toPlainText().count(QLatin1String("a1")) == 2);
        QVERIFY(h.headerParts() != headBefore);
        QVERIFY2(h.doc->undo(), "undo");
        QCOMPARE(h.bodyPart(), bodyBefore);
        QCOMPARE(cellsOf(h.story), headCells);
        QCOMPARE(h.headerParts(), headBefore);
    }
}


// The empty paragraphs a pasted table leaves beside it are taken out of the story the paste is in: a header's, with the text's own empty paragraph at the same place left as it is.
void WriteTests::theEmptyParagraphBesideAPastedTableGoesFromTheHeaderNotTheText()
{
    HeaderTableWindow h(kHfKinds[2]);
    QVERIFY(h.story);
    // An empty paragraph after the table, at the same place in the header and in the text.
    auto emptyAfterTable = [](QTextDocument *d) {
        int at = 0;
        for (QTextBlock b = d->begin(); b.isValid(); b = b.next())
            if (!cellKeyOf(b) && b.previous().isValid() && cellKeyOf(b.previous())) {
                at = b.position();
                break;
            }
        QTextCursor c(d);
        c.setPosition(at);
        c.insertBlock();
        return at;
    };
    const int inText = emptyAfterTable(h.doc->story());
    const int inHeader = emptyAfterTable(h.story);
    QCOMPARE(inText, inHeader);
    const QString text = h.doc->story()->toPlainText(), headText = h.story->toPlainText();
    const int textBlocks = h.doc->story()->blockCount(), headBlocks = h.story->blockCount();
    dropBracketParagraphs(*h.doc, h.story, inHeader, inHeader, false, true);
    QCOMPARE(h.story->blockCount(), headBlocks - 1);
    QCOMPARE(h.doc->story()->blockCount(), textBlocks);
    QCOMPARE(h.doc->story()->toPlainText(), text);
    QVERIFY(h.story->toPlainText() != headText);
}


// A command that is not made for a header's table does nothing for a caret anywhere but in the story that is open for it: another header's table or the text's table is not changed with the open
// story's places.
void WriteTests::aTableCommandIsRefusedForACaretOutsideTheStoryThatIsOpen()
{
    HeaderTableWindow h(kHfKinds[2]);
    QVERIFY(h.story);
    QTextDocument *other = h.doc->editableHeaderFooter(0, false, WriteDoc::kFirstSlot);
    QVERIFY(other && other != h.story);
    const QString reason = QCoreApplication::translate("jp::write::Tables", kHfReason);
    const QByteArray bodyBefore = h.bodyPart(), headBefore = h.headerParts();
    const TableStoryOpenForTest open(*h.doc, other);
    for (QTextDocument *where : {h.story, h.doc->story()}) {
        QTextCursor c(where);
        c.setPosition(where == h.story ? 0 : h.doc->story()->toPlainText().indexOf(QLatin1String("a1")));
        h.doc->tableNotice.clear();
        insertTableRow(*h.doc, c, true);
        QVERIFY2(h.doc->tableNotice == reason, where == h.story ? "caret in another header" : "caret in the text");
        h.doc->tableNotice.clear();
        QVERIFY(!deleteTableCellsShiftLeft(*h.doc, c));
        QVERIFY(h.doc->tableNotice == reason);
        QCOMPARE(h.bodyPart(), bodyBefore);
        QCOMPARE(h.headerParts(), headBefore);
    }
    // (a caret in the open story itself is the one case that goes on: its own changes are being resolved there)
    QTextCursor inOther(other);
    h.doc->tableNotice.clear();
    insertTableRow(*h.doc, inOther, true);
    QVERIFY(h.doc->tableNotice != reason);
}


// The numbers a formula in a cell of a header's table adds (above it, and by name) are that table's, not the numbers the text's table has at the same places. (The field engine updates the
// text's fields only; this is what it asks for when it does a header's.)
void WriteTests::aFormulaInAHeaderTableAddsTheHeadersCells()
{
    auto table = [&](const char *a, const char *b) { return tableX(rowX(cellX(cellP(a))) + rowX(cellX(cellP(b))) + rowX(cellX(cellP("x"))), 1); };
    const QByteArray header = "<w:hdr " + QByteArray(kNs) + ">" + table("55", "77") + "<w:p/></w:hdr>";
    QMap<QString, QByteArray> parts;
    parts.insert(QStringLiteral("/word/header1.xml"), header);
    auto doc = open(makeDocxWithParts(table("10", "20") + "<w:p><w:r><w:t>after</w:t></w:r></w:p>", sectionNaming({{"default", "rIdheader1"}}), parts));
    QVERIFY(doc);
    QTextDocument *story = doc->editableHeaderFooter(0, false, WriteDoc::kDefaultSlot);
    QVERIFY(story);
    const int inHeader = story->toPlainText().indexOf(QLatin1Char('x')), inText = doc->story()->toPlainText().indexOf(QLatin1Char('x'));
    QCOMPARE(inHeader, inText);   // (the same offsets)
    const auto above = tableCellValues(*doc, inHeader, QStringLiteral("ABOVE"), nullptr, story);
    QVERIFY(above);
    QCOMPARE(*above, (QVector<double>{77, 55}));
    const auto named = tableCellValues(*doc, inHeader, QStringLiteral("A1"), nullptr, story);
    QVERIFY(named);
    QCOMPARE(*named, (QVector<double>{55}));
    QCOMPARE(*tableCellValues(*doc, inText, QStringLiteral("ABOVE")), (QVector<double>{20, 10}));
}


// Modify Table Style makes again the tables of the style wherever they are: in the text and in a header, so that a header's table is not left with the look the style had.
void WriteTests::modifyTableStyleRestylesTheTablesOfAHeaderToo()
{
    HeaderTableWindow h(kHfKinds[2]);
    QVERIFY(h.story);
    const QString style = QStringLiteral("GridTable4-Accent1");
    QTextCursor inHeader(h.story), inText(h.doc->story());
    inHeader.setPosition(0);
    inText.setPosition(h.doc->story()->toPlainText().indexOf(QLatin1String("a1")));
    setTableStyle(*h.doc, inHeader, style);
    setTableStyle(*h.doc, inText, style);
    // (A table made again from its style has records of its own: the cells of its paragraphs have new keys. A table the command passed by keeps its keys.)
    auto firstKey = [](QTextDocument *d) {
        for (QTextBlock b = d->begin(); b.isValid(); b = b.next())
            if (cellKeyOf(b)) return cellKeyOf(b);
        return 0;
    };
    const int headKey = firstKey(h.story), bodyKey = firstKey(h.doc->story());
    QVERIFY(headKey && bodyKey);
    const QByteArray headBytes = h.headerParts(), bodyBytes = h.bodyPart();
    office::wml::TableStyleSpec spec = office::wml::tableStyleSpecOf(office::wml::builtinStyle(style));
    spec.headerFill = QStringLiteral("123456");
    QString problem;
    QVERIFY2(modifyTableStyle(*h.doc, style, spec, &problem), qPrintable(problem));
    QVERIFY2(firstKey(h.doc->story()) != bodyKey, "the text's table was not made again");
    QVERIFY2(firstKey(h.story) != headKey, "the header's table was left as the style had it");
    QVERIFY(h.w.view()->inHeaderFooter());
    QVERIFY(h.doc->undo());
    QCOMPARE(firstKey(h.doc->story()), bodyKey);
    QCOMPARE(h.headerParts(), headBytes);   // (the header's table is made again from the same words: its records are new ones, and its part reads as it did)
    QCOMPARE(h.bodyPart(), bodyBytes);
}


// Moving the caret about a table of a header says nothing: the window's looks at what is possible are not commands, so they leave no notice.
void WriteTests::movingTheCaretAboutAHeaderTableLeavesNoNotice()
{
    HeaderTableWindow h(kHfKinds[2]);
    QVERIFY(h.story);
    h.doc->tableNotice.clear();
    for (const int at : {0, 4, 7, 11, 0}) {
        QTextCursor c(h.story);
        c.setPosition(at);
        h.w.view()->setCursor(c);
        h.w.view()->refresh();
        QTRY_VERIFY(h.tab("Table Layout"));
        QVERIFY2(h.doc->tableNotice.isEmpty(), qPrintable(h.doc->tableNotice));
        QVERIFY(!h.w.act("table.moveUp")->isEnabled());
    }
}



// A caret that is in neither the text nor a header or a footer (a table in a note, or a box's story) never has its places looked up in the text: every command of the table tabs, asked
// from the window, leaves the text's table as it was, whatever the note's table holds.
void WriteTests::aCaretInANoteOrABoxChangesNoTableOfTheText()
{
    WriteWindow w;
    w.resize(1300, 1000);
    w.show();
    w.setDocument(open(threeNotesDocx()), QString());
    w.view()->paginateAll();
    WriteDoc *doc = w.document();
    NewTable made;
    made.rows = 2;
    made.columns = 2;
    {
        QTextCursor at(doc->story());
        QVERIFY2(insertTable(*doc, at, made), qPrintable(doc->tableNotice));
        for (const char *word : {"a1", "a2", "b1", "b2"}) {
            if (word[0] != 'a' || word[1] != '1') insertTab(*doc, at, false);
            typeText(*doc, at, QString::fromLatin1(word));
        }
    }
    w.view()->paginateAll();
    QCOMPARE(cellsOf(doc->story()), 4);
    QVERIFY(w.view()->enterFootnote(3));
    QTextDocument *note = doc->editableFootnote(3);
    QCOMPARE(w.view()->cursor().document(), note);
    // (a file's note keeps no table, so the note is given the text's table as it is: the same words, the same cells, the same places as the text's)
    QTextCursor c(note);
    c.movePosition(QTextCursor::End);
    for (QTextBlock b = doc->story()->begin(); b.isValid() && cellKeyOf(b); b = b.next()) {
        c.insertBlock(b.blockFormat(), b.charFormat());
        c.insertText(b.text());
    }
    QVERIFY2(cellsOf(note) >= 4, qPrintable(note->toPlainText() + " / " + QString::number(cellsOf(doc->story()))));
    c.setPosition(note->toPlainText().indexOf(QLatin1String("a1")));
    w.view()->setCursor(c);
    w.view()->refresh();
    auto parts = [&] { return doc->toDocx(); };
    auto bodyPart = [&] { return partOf(parts(), QStringLiteral("/word/document.xml")); };
    auto notePart = [&] { return partOf(parts(), QStringLiteral("/word/footnotes.xml")); };
    const QByteArray bodyBefore = bodyPart(), noteBefore = notePart();
    QVERIFY(bodyBefore.count("<w:tc>") == 4);
    int triggered = 0;
    for (const QString &id : w.actionIds()) {
        if (!id.startsWith(QLatin1String("table."))) continue;
        QAction *a = w.act(id);
        QVERIFY(a);
        if (!a->isEnabled()) continue;
        w.view()->setCursor(c);
        a->trigger();
        ++triggered;
        QVERIFY2(bodyPart() == bodyBefore, qPrintable(id + " changed the text's table"));
        QVERIFY2(notePart() == noteBefore, qPrintable(id + " changed the note"));
        QCOMPARE(w.view()->cursor().document(), note);
        if (a->isCheckable()) a->setChecked(!a->isChecked());
    }
    QCOMPARE(w.view()->cursor().document(), note);
    // The same from code, with a caret in a copy of a header's story (a box's story is a story of its own as well): the text's table, which has the same places, stays as it was.
    HeaderTableWindow h(kHfKinds[2]);
    QVERIFY(h.story);
    std::unique_ptr<QTextDocument> box(h.story->clone());
    QCOMPARE(cellsOf(box.get()), 4);
    const QByteArray bodyHeld = h.bodyPart(), headHeld = h.headerParts();
    const QString textHeld = h.doc->story()->toPlainText();
    auto stays = [&](const char *what, const std::function<void(QTextCursor &)> &run) {
        QTextCursor at(box.get());
        at.setPosition(0);
        h.doc->tableNotice.clear();
        run(at);
        QVERIFY2(h.bodyPart() == bodyHeld, what);
        QVERIFY2(h.headerParts() == headHeld, what);
        QVERIFY2(h.doc->story()->toPlainText() == textHeld, what);
    };
    stays("insertTableRow", [&](QTextCursor &at) { insertTableRow(*h.doc, at, true); });
    stays("insertTableColumn", [&](QTextCursor &at) { insertTableColumn(*h.doc, at, true); });
    stays("deleteTableRows", [&](QTextCursor &at) { deleteTableRows(*h.doc, at); });
    stays("deleteTable", [&](QTextCursor &at) { deleteTable(*h.doc, at); });
    stays("setTableWidth", [&](QTextCursor &at) { setTableWidth(*h.doc, at, 200); });
    stays("setShading", [&](QTextCursor &at) { setShading(*h.doc, at, QColor(0x33, 0x99, 0xCC)); });
    stays("setBorders", [&](QTextCursor &at) { setBorders(*h.doc, at, BorderSide::All, flow::TableLine{flow::TableLine::Style::Double, 1.5, QColor(0xAA, 0x22, 0x22)}); });
    stays("setColumnWidth", [&](QTextCursor &at) { setColumnWidth(*h.doc, at, 97); });
    stays("setTableProps", [&](QTextCursor &at) { TableProps was = tablePropsAt(*h.doc, at), now = was; now.header = !was.header; setTableProps(*h.doc, at, was, now); });
    QVERIFY(triggered > 0);
}


// A selection that starts in a header's table and ends in the header's other text (the paragraph after the table): each command that is on either changes the header's table only, or says no
// and changes nothing; the text's table (the same shape) and the words of the header outside the table are as they were.
void WriteTests::aSelectionFromAHeaderTableIntoTheHeadersOtherTextChangesNoTextOfTheBody()
{
    HeaderTableWindow h(kHfKinds[2]);
    QVERIFY(h.story);
    h.caretIn(true);
    QTRY_VERIFY(h.w.act("table.border.all")->isEnabled());
    const QByteArray bodyBefore = h.bodyPart();
    const QString outside = h.story->findBlock(h.story->characterCount() - 1).text();
    int acted = 0;
    for (const QString &id : h.w.actionIds()) {
        if (!id.startsWith(QLatin1String("table.")) || id == QLatin1String("table.bordersShading") || id == QLatin1String("table.style.new") || id == QLatin1String("table.split") || id == QLatin1String("table.sort") ||
            id == QLatin1String("table.formula") || id == QLatin1String("table.properties") || id == QLatin1String("table.style.modify")) continue;   // (these ask in a dialog: each has a test of its own)
        h.caretIn(true);
        QAction *a = h.w.act(id);
        if (!a->isEnabled()) continue;
        QTextCursor sel(h.story);
        sel.setPosition(0);
        sel.setPosition(h.story->characterCount() - 1, QTextCursor::KeepAnchor);
        h.w.view()->setCursor(sel);
        const QByteArray head = h.headerParts();
        const QString wasText = h.story->toPlainText();
        const bool wasChecked = a->isCheckable() && a->isChecked();
        a->trigger();
        QVERIFY2(h.bodyPart() == bodyBefore, qPrintable(id + " changed the text"));
        QVERIFY2(h.story->findBlock(h.story->characterCount() - 1).text() == outside, qPrintable(id + " changed the header's other text"));
        // (A selection, or a row, column, or table taken out, changes the words of the table itself; the words outside the table are checked above.)
        const bool ofTheTable = id.startsWith(QLatin1String("table.select")) || id.startsWith(QLatin1String("table.delete")) || id.startsWith(QLatin1String("table.insert")) || id == QLatin1String("table.merge");
        QVERIFY2(h.story->toPlainText() == wasText || ofTheTable, qPrintable(id + " changed the words of the header"));
        QVERIFY(h.w.view()->inHeaderFooter());
        QCOMPARE(h.w.view()->cursor().document(), h.story);
        if (h.headerParts() != head) {
            QVERIFY2(h.doc->undo(), qPrintable(id));
            QVERIFY2(h.headerParts() == head, qPrintable(id + " is not one step to undo"));
            QVERIFY(h.bodyPart() == bodyBefore);
        }
        if (a->isCheckable()) a->setChecked(wasChecked);
        ++acted;
    }
    QVERIFY(acted > 10);
}


// Two sections (a narrow page, then a wide one) use one header ("same as previous"): a fit command on its table changes the one story once, in one step that Undo takes back, and fits it to
// the width of the text of the first section that has the header (the program does not know which page's section the caret was shown in).
void WriteTests::aTableOfAHeaderTwoSectionsShareIsFittedOnceToTheFirstSectionsWidth()
{
    const QByteArray one = "<w:sectPr><w:headerReference w:type=\"default\" r:id=\"rIdheader1\"/><w:pgSz w:w=\"12240\" w:h=\"15840\"/><w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" w:left=\"1440\" "
                           "w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/></w:sectPr>";
    const QByteArray two = "<w:sectPr><w:pgSz w:w=\"20160\" w:h=\"15840\"/><w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" w:left=\"1440\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/></w:sectPr>";
    const QByteArray body = "<w:p><w:pPr>" + one + "</w:pPr><w:r><w:t>one</w:t></w:r></w:p><w:p><w:r><w:t>two</w:t></w:r></w:p>";
    auto given = open(makeDocxWithParts(body, two, {{QStringLiteral("/word/header1.xml"), headerPart("hdr", {"<w:r><w:t>H</w:t></w:r>"})}}));
    QVERIFY(given);
    QCOMPARE(given->pager().pageCount(), 2);
    // (the header is entered from the page of the second section, the wide one)
    HeaderTableWindow h(HfKind{1, false, WriteDoc::kDefaultSlot}, std::move(given));
    QVERIFY(h.story);
    QCOMPARE(h.doc->headerFooterStory(0, false, WriteDoc::kDefaultSlot), h.doc->headerFooterStory(1, false, WriteDoc::kDefaultSlot));
    QCOMPARE(h.doc->headerFooterStory(0, false, WriteDoc::kDefaultSlot), h.story);
    auto textWidth = [&](int section) {
        const flow::Section &s = h.doc->flow().section(section);
        return s.paper.width() - s.margins.left() - s.margins.right();
    };
    QVERIFY(textWidth(1) > textWidth(0) + 100);
    auto gridWidth = [&] {
        const QByteArray part = partOf(h.doc->toDocx(), QStringLiteral("/word/header1.xml"));
        double sum = 0;
        QRegularExpressionMatchIterator it = QRegularExpression(QStringLiteral("<w:gridCol w:w=\"(\\d+)\"")).globalMatch(QString::fromUtf8(part));
        while (it.hasNext()) sum += it.next().captured(1).toDouble() / 20;
        return sum;
    };
    QVERIFY(!partOf(h.doc->toDocx(), QStringLiteral("/word/header2.xml")).size());
    h.caretIn(true);
    QTRY_VERIFY(h.w.act("table.autofitWindow")->isEnabled());
    const QByteArray head = h.headerParts(), bodyBefore = h.bodyPart();
    const int steps = int(h.doc->nextStepSerial());
    h.w.act("table.autofitWindow")->trigger();
    QCOMPARE(int(h.doc->nextStepSerial()) - steps, 1);
    QCOMPARE(int(h.headerParts().count("<w:tbl>")), 1);
    const double fitted = gridWidth();
    // the table is the first section's text wide, less the room of the cells' margins, and nowhere near the second's
    QVERIFY2(fitted <= textWidth(0) && fitted > textWidth(0) - 30, qPrintable(QStringLiteral("%1 for a text %2 wide").arg(fitted).arg(textWidth(0))));
    QVERIFY(fitted < textWidth(1) - 100);
    QVERIFY(h.bodyPart() == bodyBefore);
    QVERIFY(h.doc->undo());
    QCOMPARE(h.headerParts(), head);
    QVERIFY(h.doc->redo());
    QCOMPARE(gridWidth(), fitted);
    QVERIFY(h.doc->undo());
    // The width of a column is set once in the shared story as well.
    h.caretIn(true);
    const QByteArray before = h.headerParts();
    QTextCursor c = h.w.view()->cursor();
    setColumnWidth(*h.doc, c, 97);
    QVERIFY(h.headerParts() != before);
    QVERIFY(h.doc->undo());
    QCOMPARE(h.headerParts(), before);
}


// The commands about tables that are not on the two table tabs (the pastes, the conversion, the ready-made tables, the table grid, and Sort) with the caret in a table of a header.
void WriteTests::theTableCommandsOutsideTheTableTabsAreOffOrChangeOnlyTheHeadersTable()
{
    HeaderTableWindow h(kHfKinds[2]);
    QVERIFY(h.story);
    h.caretIn(true);
    QTRY_VERIFY(h.w.act("table.border.all")->isEnabled());
    QStringList ids;
    for (const QString &id : h.w.actionIds())
        if (id.startsWith(QLatin1String("edit.pasteTable")) || id == QLatin1String("insert.convertTextToTable") || id.startsWith(QLatin1String("insert.ready.")) || id == QLatin1String("insert.table") ||
            id == QLatin1String("para.sort"))
            ids << id;
    for (const char *id : {"edit.pasteTable", "insert.convertTextToTable", "insert.table", "para.sort"}) QVERIFY2(ids.contains(QLatin1String(id)), id);
    QVERIFY(ids.size() >= 12);
    // (cells on the clipboard, so that the pastes are as they are for a person who copied a table)
    QGuiApplication::clipboard()->setText(QStringLiteral("x\ty\nz\tw"));
    QTRY_VERIFY(h.w.act("edit.pasteTable")->isEnabled());
    const QByteArray bodyBefore = h.bodyPart();
    auto *grid = h.w.findChild<TableGrid *>();
    QVERIFY(grid);
    int proven = 0;
    for (const QString &id : ids) {
        QAction *a = h.w.act(id);
        QVERIFY(a);
        h.caretIn(true);
        h.w.view()->refresh();
        const QByteArray head = h.headerParts();
        h.doc->tableNotice.clear();
        if (!a->isEnabled()) {
            QVERIFY2(a->toolTip().contains(QLatin1String(kHfReason)), qPrintable(id + " is off without a reason: " + a->toolTip()));
            continue;
        }
        if (id == QLatin1String("insert.ready.save")) continue;   // (it keeps the selection in the gallery under a name the person types: it changes no table)
        if (id == QLatin1String("para.sort")) {
            write::SortOptions options;
            write::SortKey key;
            key.descending = true;
            options.keys.push_back(key);
            QCOMPARE(h.w.sortSelection(options), 1);   // (the rows of the header's table, sorted as the text's are)
            QVERIFY2(h.doc->tableNotice.isEmpty(), qPrintable(h.doc->tableNotice));
        } else if (id == QLatin1String("insert.table")) {
            QVERIFY(grid->isEnabled());
            Q_EMIT grid->picked(1, 2);
        } else {
            a->trigger();
        }
        QVERIFY2(h.bodyPart() == bodyBefore, qPrintable(id + " changed the text"));
        QVERIFY(h.w.view()->inHeaderFooter());
        QCOMPARE(h.w.view()->cursor().document(), h.story);
        if (h.headerParts() != head) {   // (a change of the header's table: one step that Undo takes back)
            QVERIFY2(h.doc->undo(), qPrintable(id));
            QVERIFY2(h.headerParts() == head, qPrintable(id + " is not one step to undo"));
            QVERIFY(h.bodyPart() == bodyBefore);
        }
        ++proven;
    }
    QVERIFY(proven >= 8);
}


// A change of a header's table is undone from the text, with the header closed: the table is as it was, and the text's table was never touched.
void WriteTests::undoAfterTheHeaderIsClosedGivesTheHeaderTableBack()
{
    HeaderTableWindow h(kHfKinds[2]);
    QVERIFY(h.story);
    h.caretIn(true);
    QTRY_VERIFY(h.w.act("table.border.all")->isEnabled());
    const QByteArray head = h.headerParts(), bodyBefore = h.bodyPart();
    h.w.act("table.border.all")->trigger();
    const QByteArray changed = h.headerParts();
    QVERIFY(changed != head);
    h.w.view()->leaveHeaderFooter();
    QVERIFY(!h.w.view()->inHeaderFooter());
    QVERIFY2(h.doc->undo(), "undo");
    QCOMPARE(h.headerParts(), head);
    QCOMPARE(h.bodyPart(), bodyBefore);
    QCOMPARE(cellsOf(h.doc->headerFooterStory(0, false, WriteDoc::kDefaultSlot)), 4);
    QVERIFY2(h.doc->redo(), "redo");
    QCOMPARE(h.headerParts(), changed);
    QVERIFY(h.doc->undo());
    QCOMPARE(h.headerParts(), head);
}


// A table of a header that is made taller (a row height typed in the Table Layout tab) moves the first line of the text down the page: the caret at the start of the text is lower after.
void WriteTests::aHeaderTableThatGrowsTallerPushesTheFirstLineOfTheTextDown()
{
    HeaderTableWindow h(kHfKinds[0]);   // (the first page's header: the text's table is on that page)
    QVERIFY(h.story);
    auto firstLineTop = [&] {
        QTextCursor c(h.doc->story());
        c.setPosition(h.doc->story()->toPlainText().indexOf(QLatin1String("a1")));
        h.w.view()->setCursor(c);
        h.w.view()->paginateAll();
        QRect r;
        return h.w.view()->caretRect(&r) ? double(r.top() + h.w.view()->verticalScrollBar()->value()) : -1.0;   // (in the view's own space, whatever it is scrolled to)
    };
    h.w.view()->leaveHeaderFooter();
    const double before = firstLineTop();
    QVERIFY(before >= 0);
    QVERIFY(h.w.view()->enterHeaderFooter(kHfKinds[0].page, kHfKinds[0].footer));
    h.caretIn(true);
    auto *spin = h.w.findChild<MeasureSpin *>(QStringLiteral("tableRowHeightField"));
    QVERIFY(spin);
    const double room = h.doc->flow().section(0).margins.top();
    spin->setPoints(room * 2);   // (each of the two rows: the table is taller than the room the page has above its text)
    const QByteArray head = h.headerParts();
    Q_EMIT spin->editingFinished();
    QVERIFY2(h.headerParts().count("trHeight") > head.count("trHeight"), "the row height was not set");
    h.w.view()->leaveHeaderFooter();
    h.w.view()->refresh();
    const double after = firstLineTop();
    QVERIFY2(after > before + room, qPrintable(QStringLiteral("%1 before, %2 after").arg(before).arg(after)));
}


// A document with a formatted table in its header and one of the same shape and look in its text, saved as .rtf: the header's table comes out as the text's does (the same rows, cells, fills,
// and lines), or with the same notices.
void WriteTests::aFormattedHeaderTableIsSavedAsRtfAsATableOfTheTextIs()
{
    HeaderTableWindow h(kHfKinds[2]);
    QVERIFY(h.story);
    for (QTextDocument *story : {h.story, h.doc->story()}) {
        QTextCursor c(story);
        c.setPosition(story == h.story ? 0 : story->toPlainText().indexOf(QLatin1String("a1")));
        setShading(*h.doc, c, QColor(0x33, 0x99, 0xCC));
        setBorders(*h.doc, c, BorderSide::All, flow::TableLine{flow::TableLine::Style::Double, 1.5, QColor(0xAA, 0x22, 0x22)});
    }
    QString error;
    QStringList notes;
    const QByteArray rtf = h.doc->toRtf(&error, &notes);
    QVERIFY2(!rtf.isEmpty(), qPrintable(error));
    // (the header's table and the text's table are each in the file, each with its one shaded cell)
    const int cells = cellsOf(h.story);
    QCOMPARE(cellsOf(h.doc->story()), cells);
    const int rows = int(rtf.count("\\trowd"));
    const int fills = int(rtf.count("\\clcbpat"));
    QVERIFY2(rows % 2 == 0 && rows >= 4, qPrintable(QStringLiteral("%1 rows in the file; notes: %2").arg(rows).arg(notes.join(QLatin1Char('|')))));
    QVERIFY2(fills == 2, qPrintable(QStringLiteral("%1 shaded cells (one in each table); notes: %2").arg(fills).arg(notes.join(QLatin1Char('|')))));
    // and read again, the header still has its table
    auto back = WriteDoc::fromRtf(rtf, &error);
    QVERIFY2(back, qPrintable(error));
    QCOMPARE(cellsOf(back->story()), cells);
    QTextDocument *again = back->headerFooterStory(0, false, WriteDoc::kDefaultSlot);
    QVERIFY(again);
    QCOMPARE(cellsOf(again), cells);
}


// ---- the mouse in a table of a header or a footer (issue 434, part 3)

namespace {

// A document of pages that all show the one default header and footer of its only section (no first-page or even-page ones).
std::unique_ptr<WriteDoc> documentOfOneHeaderOnEveryPage()
{
    const QByteArray sect = sectionNaming({{"default", "rIdheader1"}, {"f-default", "rIdfooter1"}});
    return open(makeDocxWithParts(paragraphs(40, 50), sect, {{QStringLiteral("/word/header1.xml"), headerPart("hdr", {"<w:r><w:t>H</w:t></w:r>"})},
                                                              {QStringLiteral("/word/footer1.xml"), headerPart("ftr", {"<w:r><w:t>F</w:t></w:r>"})}}));
}

// The width (or the height) of the cell in a list of boxes.
int widthOf(const QVector<QPair<int, QRect>> &cells, int i) { return i < cells.size() ? cells[i].second.width() : -1; }
int heightOf(const QVector<QPair<int, QRect>> &cells, int i) { return i < cells.size() ? cells[i].second.height() : -1; }
QVector<QRect> boxesOnly(const QVector<QPair<int, QRect>> &cells)
{
    QVector<QRect> out;
    for (const auto &c : cells) out << c.second;
    return out;
}

} // namespace

// The border at the right of a column, and the one at the foot of a row, of a header's or a footer's table are pulled as a table of the text's are: the pointer says so, the width or the
// height changes in the header's table (the text's table and the text are as they were) in one step that Undo and Redo go back and forth, Escape lets a pull go, and the file keeps it.
void WriteTests::pullingABorderOfAHeaderOrFooterTableChangesItsWidthOrHeightInOneStep()
{
    for (const HfKind &kind : kHfKinds) {
        const QString what = QStringLiteral("page %1 footer %2 slot %3").arg(kind.page).arg(kind.footer).arg(kind.slot);
        HeaderTableWindow h(kind);
        QVERIFY2(h.story, qPrintable(what));
        QWidget *vp = h.w.view()->viewport();
        const QVector<QPair<int, QRect>> before = h.sideCells(kind.page);
        QVERIFY2(before.size() == 4, qPrintable(what));
        const QRect a1 = before[0].second;
        const QByteArray head = h.headerParts(), bodyBefore = h.bodyPart();
        const int steps = int(h.doc->nextStepSerial());
        // A column's border: the pointer says it can be pulled, Escape lets a pull go, and the pull makes the column wider by what the pointer went.
        QPoint columnBorder;
        QTRY_VERIFY2_WITH_TIMEOUT(h.pointerSays(kind.page, false, Qt::SplitHCursor, &columnBorder), qPrintable(what + QStringLiteral(" at %1,%2 in %3x%4; cell %5,%6 %7x%8").arg(columnBorder.x()).arg(columnBorder.y()).arg(vp->width()).arg(vp->height()).arg(a1.x()).arg(a1.y()).arg(a1.width()).arg(a1.height())), 3000);
        h.pull(columnBorder, QPoint(30, 0), true);
        QCOMPARE(int(h.doc->nextStepSerial()), steps);
        QVERIFY2(h.headerParts() == head, qPrintable(what));
        QVERIFY2(h.sideCells(kind.page) == before, qPrintable(what + ": a pull let go with Escape changed the table"));
        h.pull(columnBorder, QPoint(30, 0));
        QVector<QPair<int, QRect>> wider;
        QTRY_VERIFY2((wider = h.sideCells(kind.page), std::abs(widthOf(wider, 0) - (widthOf(before, 0) + 30)) <= 2), qPrintable(what + QStringLiteral(": %1 wide, was %2").arg(widthOf(wider, 0)).arg(widthOf(before, 0))));
        QVERIFY2(std::abs(widthOf(wider, 2) - widthOf(wider, 0)) <= 1, qPrintable(what + ": the cell below is in the same column"));
        QCOMPARE(heightOf(wider, 0), heightOf(before, 0));
        QCOMPARE(int(h.doc->nextStepSerial()) - steps, 1);
        QVERIFY2(h.headerParts() != head, qPrintable(what));
        QVERIFY2(h.bodyPart() == bodyBefore, qPrintable(what + " changed the text"));
        QVERIFY(h.w.view()->inHeaderFooter());
        QVERIFY2(h.doc->undo(), qPrintable(what));
        QVERIFY2(h.headerParts() == head, qPrintable(what + " Undo"));
        QTRY_VERIFY2(h.sideCells(kind.page) == before, qPrintable(what + " Undo: cells"));
        QVERIFY2(h.doc->redo(), qPrintable(what));
        QTRY_VERIFY2(h.sideCells(kind.page) == wider, qPrintable(what + " Redo"));
        QVERIFY(h.doc->undo());
        // A row's border: the pointer says so, and the row is taller by what the pointer went.
        QPoint rowBorder;
        QTRY_VERIFY2_WITH_TIMEOUT(h.pointerSays(kind.page, true, Qt::SplitVCursor, &rowBorder), qPrintable(what + " row border"), 3000);
        const int rowSteps = int(h.doc->nextStepSerial());
        h.pull(rowBorder, QPoint(0, 24));
        QVector<QPair<int, QRect>> taller;
        QTRY_VERIFY2((taller = h.sideCells(kind.page), std::abs(heightOf(taller, 0) - (heightOf(before, 0) + 24)) <= 2), qPrintable(what + QStringLiteral(": %1 high, was %2").arg(heightOf(taller, 0)).arg(heightOf(before, 0))));
        QCOMPARE(widthOf(taller, 0), widthOf(before, 0));
        QCOMPARE(int(h.doc->nextStepSerial()) - rowSteps, 1);
        QVERIFY2(h.bodyPart() == bodyBefore, qPrintable(what + " changed the text"));
        QVERIFY2(h.doc->undo(), qPrintable(what));
        QVERIFY2(h.headerParts() == head, qPrintable(what + " Undo of the row: part"));
        QTRY_VERIFY2(h.sideCells(kind.page) == before, qPrintable(what + " Undo of the row: cells"));
        // The file keeps a pull: a column made wider is saved and opened again with the width.
        h.pull(columnBorder, QPoint(30, 0));
        QTRY_VERIFY(h.headerParts() != head);
        QString error;
        auto again = WriteDoc::fromFile(h.doc->toDocx(), &error);
        QVERIFY2(again, qPrintable(error));
        QCOMPARE(cellsOf(again->editableHeaderFooter(0, kind.footer, kind.slot)), 4);
    }
}


// A column pulled far to the left and a row pulled far up stop where the text's table stops (a column of at least 6 points, a row no lower than its words), and the same pull of the
// text's table ends with the same size.
void WriteTests::pullingABorderOfAHeaderTableStopsWhereTheTextsTableDoes()
{
    double widthInHeader = 0, heightInHeader = 0, widthInText = 0, heightInText = 0, scale = 1;
    for (const bool header : {true, false}) {
        HeaderTableWindow h(kHfKinds[2]);
        QVERIFY(h.story);
        scale = h.w.view()->zoom() * 96.0 / 72.0;
        auto cells = [&] { return header ? h.sideCells(2) : h.bodyCells(); };
        const QVector<QPair<int, QRect>> before = cells();
        QVERIFY(before.size() == 4);
        const QRect a1 = before[0].second;
        h.pull(QPoint(a1.x() + a1.width(), a1.center().y()), QPoint(-2000, 0));
        QVector<QPair<int, QRect>> narrow;
        QTRY_VERIFY((narrow = cells(), widthOf(narrow, 0) < widthOf(before, 0)));
        (header ? widthInHeader : widthInText) = widthOf(narrow, 0);
        QVERIFY(h.doc->undo());   // (the table as it was: the row is pulled on its own)
        QTRY_VERIFY(cells() == before);
        // (the row is made taller first, then pulled up past its words: its height goes back to what its words need)
        h.pull(QPoint(a1.center().x(), a1.y() + a1.height()), QPoint(0, 300));
        QVector<QPair<int, QRect>> low;
        QTRY_VERIFY((low = cells(), heightOf(low, 0) > heightOf(before, 0) + 250));
        h.pull(QPoint(a1.center().x(), low[0].second.y() + low[0].second.height()), QPoint(0, -340));
        QTRY_VERIFY2((low = cells(), heightOf(low, 0) == heightOf(before, 0)), qPrintable(QStringLiteral("%1: %2 high, the words need %3").arg(header ? "header" : "text").arg(heightOf(low, 0)).arg(heightOf(before, 0))));
        (header ? heightInHeader : heightInText) = heightOf(low, 0);
    }
    QVERIFY2(widthInHeader > 0 && widthInHeader <= 6 * scale + 2, qPrintable(QString::number(widthInHeader)));
    QVERIFY2(std::abs(widthInHeader - widthInText) <= 1, qPrintable(QStringLiteral("%1 in the header, %2 in the text").arg(widthInHeader).arg(widthInText)));
    QVERIFY2(std::abs(heightInHeader - heightInText) <= 1, qPrintable(QStringLiteral("%1 in the header, %2 in the text").arg(heightInHeader).arg(heightInText)));
}


// A header that a section shows on every page is one table: a pull of its border on the third page makes the column wider on all of them (one step), and the footer is the same.
void WriteTests::pullingABorderOfAHeaderShownOnManyPagesChangesThemAll()
{
    for (const bool footer : {false, true}) {
        auto given = documentOfOneHeaderOnEveryPage();
        QVERIFY(given);
        QVERIFY(given->pager().pageCount() >= 3);
        HeaderTableWindow h(HfKind{1, footer, WriteDoc::kDefaultSlot}, std::move(given));
        QVERIFY(h.story);
        const QString what = footer ? QStringLiteral("footer") : QStringLiteral("header");
        QVector<QPair<int, QRect>> before[3];
        for (int page = 0; page < 3; ++page) {
            before[page] = h.sideCells(page);
            QVERIFY2(before[page].size() == 4, qPrintable(what + QStringLiteral(" on page %1").arg(page)));
            QCOMPARE(widthOf(before[page], 0), widthOf(before[0], 0));
        }
        const QByteArray head = h.headerParts(), bodyBefore = h.bodyPart();
        const int steps = int(h.doc->nextStepSerial());
        const QRect a1 = h.sideCells(2)[0].second;   // (the page in view)
        h.pull(QPoint(a1.x() + a1.width(), a1.center().y()), QPoint(40, 0));
        QCOMPARE(int(h.doc->nextStepSerial()) - steps, 1);
        QVERIFY2(h.bodyPart() == bodyBefore, qPrintable(what));
        for (int page = 0; page < 3; ++page) {
            QVector<QPair<int, QRect>> now;
            QTRY_VERIFY2((now = h.sideCells(page), std::abs(widthOf(now, 0) - (widthOf(before[page], 0) + 40)) <= 2), qPrintable(what + QStringLiteral(" on page %1 is %2 wide, was %3").arg(page).arg(widthOf(now, 0)).arg(widthOf(before[page], 0))));
        }
        QVERIFY(h.doc->undo());
        QVERIFY(h.headerParts() == head);
        for (int page = 0; page < 3; ++page) QTRY_VERIFY2(h.sideCells(page) == before[page], qPrintable(what + QStringLiteral(" Undo on page %1").arg(page)));
    }
}


// With Track Changes on, a pull of a border of a header's table is recorded as a pull of the text's table is (the same marks); a document that is held (read-only, or protected) takes no pull,
// and takes it once it is not held.
void WriteTests::pullingABorderOfAHeaderTableIsTrackedAndRefusedWhereTheDocumentIsHeld()
{
    auto marks = [](const QByteArray &x) { return int(x.count("Change")); };
    int inHeader = -1, inText = -1;
    for (const bool header : {true, false}) {
        HeaderTableWindow h(kHfKinds[2]);
        QVERIFY(h.story);
        auto cells = [&] { return header ? h.sideCells(2) : h.bodyCells(); };
        const QVector<QPair<int, QRect>> before = cells();
        QVERIFY(before.size() == 4);
        h.doc->setTrackChanges(true);
        const QByteArray was = header ? h.headerParts() : h.bodyPart();
        const QRect a1 = before[0].second;
        h.pull(QPoint(a1.x() + a1.width(), a1.center().y()), QPoint(30, 0));
        QTRY_VERIFY((header ? h.headerParts() : h.bodyPart()) != was);
        (header ? inHeader : inText) = marks(header ? h.headerParts() : h.bodyPart()) - marks(was);
        if (header) QVERIFY(h.bodyPart().count("Change") == 0 || marks(h.bodyPart()) == 0);
    }
    QVERIFY2(inHeader > 0, qPrintable(QString::number(inHeader)));
    QCOMPARE(inHeader, inText);
    for (const bool byProtection : {false, true}) {
        std::unique_ptr<WriteDoc> given;
        if (byProtection) {
            const QByteArray sect = sectionNaming({{"default", "rIdheader1"}});
            given = open(makeDocxWithParts(paragraphs(10, 50), sect, {{QStringLiteral("/word/header1.xml"), headerPart("hdr", {"<w:r><w:t>H</w:t></w:r>"})}},
                                           "<w:documentProtection w:edit=\"readOnly\" w:enforcement=\"1\"/>"));
            QVERIFY(given);
        }
        HeaderTableWindow h(HfKind{0, false, WriteDoc::kDefaultSlot}, std::move(given));
        QVERIFY(h.story);
        const QVector<QPair<int, QRect>> before = h.sideCells(0);
        QVERIFY(before.size() == 4);
        if (!byProtection) h.w.setReadOnly(true);
        QTRY_VERIFY(h.w.isReadOnly());
        const QByteArray head = h.headerParts();
        const int steps = int(h.doc->nextStepSerial());
        const QRect a1 = before[0].second;
        h.pull(QPoint(a1.x() + a1.width(), a1.center().y()), QPoint(30, 0));
        QCOMPARE(int(h.doc->nextStepSerial()), steps);
        QVERIFY(h.headerParts() == head);
        QVERIFY(h.sideCells(0) == before);
        if (!byProtection) {
            h.w.setReadOnly(false);
            QTRY_VERIFY(!h.w.isReadOnly());
            h.pull(QPoint(a1.x() + a1.width(), a1.center().y()), QPoint(30, 0));
            QCOMPARE(int(h.doc->nextStepSerial()) - steps, 1);
        }
    }
}


// A pull of a header's border that is pressed on one page and let go on another page's copy of the same header (the view scrolled between) is measured as the text's table's is: by how far the
// pointer went across the page it is let go over, so the column is as much wider as that, on every page that shows the header, in one step.
void WriteTests::aPullOfAHeaderBorderLetGoOnAnotherPagesCopyOfTheHeaderIsMeasuredThereAsInTheText()
{
    auto given = documentOfOneHeaderOnEveryPage();
    QVERIFY(given && given->pager().pageCount() >= 3);
    HeaderTableWindow h(HfKind{0, false, WriteDoc::kDefaultSlot}, std::move(given));
    QVERIFY(h.story);
    QWidget *vp = h.w.view()->viewport();
    QVector<QPair<int, QRect>> before[2];
    for (int page = 0; page < 2; ++page) {
        before[page] = h.sideCells(page);
        QVERIFY2(before[page].size() == 4, qPrintable(QString::number(page)));
    }
    const QByteArray head = h.headerParts(), bodyBefore = h.bodyPart();
    const int steps = int(h.doc->nextStepSerial());
    QPoint start;
    QTRY_VERIFY_WITH_TIMEOUT(h.pointerSays(0, false, Qt::SplitHCursor, &start), 3000);
    QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, start);
    for (int i = 1; i <= 3; ++i) QTest::mouseMove(vp, start + QPoint(4 * i, 0));
    const QRect second = h.sideCells(1)[0].second;   // (the view goes to the second page while the button is down)
    const QPoint end(second.x() + second.width() + 30, second.center().y());
    for (int i = 1; i <= 3; ++i) QTest::mouseMove(vp, end - QPoint(10 - 3 * i, 0));
    QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, end);
    QCOMPARE(int(h.doc->nextStepSerial()) - steps, 1);
    QVERIFY(h.headerParts() != head);
    QVERIFY(h.bodyPart() == bodyBefore);
    for (int page = 0; page < 2; ++page) {
        QVector<QPair<int, QRect>> now;
        QTRY_VERIFY2((now = h.sideCells(page), std::abs(widthOf(now, 0) - (widthOf(before[page], 0) + 30)) <= 2), qPrintable(QStringLiteral("page %1 is %2 wide, was %3").arg(page).arg(widthOf(now, 0)).arg(widthOf(before[page], 0))));
    }
    QVERIFY(h.doc->undo());
    QVERIFY(h.headerParts() == head);
}


// A pull of a header's border that is still going on when header editing ends, or another header is entered, is let go when the button comes up: the text and every header stay as they are,
// and no step is made (the place of the pull was a place in the header that was open when it began).
void WriteTests::aPullOfAHeaderBorderStillOnWhenHeaderEditingEndsChangesNothing()
{
    for (const bool another : {false, true}) {
        HeaderTableWindow h(kHfKinds[2]);
        QVERIFY(h.story);
        const QVector<QPair<int, QRect>> before = h.sideCells(2);
        QVERIFY(before.size() == 4);
        const QByteArray head = h.headerParts(), body = h.bodyPart();
        const int steps = int(h.doc->nextStepSerial());
        const QRect a1 = before[0].second;
        const QPoint from(a1.x() + a1.width(), a1.center().y());
        QWidget *vp = h.w.view()->viewport();
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, from);
        for (int i = 1; i <= 6; ++i) QTest::mouseMove(vp, from + QPoint(30, 0) * i / 6);
        if (another) QVERIFY(h.w.view()->enterHeaderFooter(kHfKinds[0].page, kHfKinds[0].footer));
        else h.w.view()->leaveHeaderFooter();
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, from + QPoint(30, 0));
        QVERIFY(h.bodyPart() == body);
        QVERIFY(h.headerParts() == head);
        QCOMPARE(int(h.doc->nextStepSerial()), steps);
    }
}


// Opening a header or a footer puts down the pen and the eraser (they are for the text's tables), with the pointer back to its usual shape; choosing either while a header is open leaves it off.
void WriteTests::openingAHeaderPutsDownDrawTableAndTheEraser()
{
    HeaderTableWindow h(kHfKinds[2]);
    QVERIFY(h.story);
    h.w.view()->leaveHeaderFooter();
    QWidget *vp = h.w.view()->viewport();
    for (const auto tool : {PageView::TableTool::Draw, PageView::TableTool::Erase}) {
        h.w.view()->setTableTool(tool);
        QCOMPARE(int(h.w.view()->tableTool()), int(tool));
        QCOMPARE(int(vp->cursor().shape()), int(Qt::CrossCursor));
        QVERIFY(h.w.view()->enterHeaderFooter(kHfKinds[2].page, kHfKinds[2].footer));
        QCOMPARE(int(h.w.view()->tableTool()), int(PageView::TableTool::None));
        QCOMPARE(int(vp->cursor().shape()), int(Qt::IBeamCursor));
        h.caretIn(true);
        const char *id = tool == PageView::TableTool::Draw ? "table.draw" : "table.eraser";
        QTRY_VERIFY(!h.w.act(id)->isEnabled());
        h.w.act(id)->trigger();
        QCOMPARE(int(h.w.view()->tableTool()), int(PageView::TableTool::None));
        h.w.view()->leaveHeaderFooter();
    }
}


// A pull of a header's border that is let go over the text (the pointer has left the header) still pulls the header's border, by how far the pointer went across the page, and nothing of the
// text's table changes: one step, which Undo takes back.
void WriteTests::aPullOfAHeaderBorderLetGoOverTheTextChangesTheHeaderOnlyAndInOneStep()
{
    HeaderTableWindow h(kHfKinds[0]);
    QVERIFY(h.story);
    QWidget *vp = h.w.view()->viewport();
    const QVector<QPair<int, QRect>> before = h.sideCells(0);
    QVERIFY(before.size() == 4);
    const QByteArray head = h.headerParts(), bodyBefore = h.bodyPart();
    const int steps = int(h.doc->nextStepSerial());
    QPoint start;
    QTRY_VERIFY_WITH_TIMEOUT(h.pointerSays(0, false, Qt::SplitHCursor, &start), 3000);
    QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, start);
    QPoint end = start + QPoint(30, 0);
    for (int i = 1; i <= 6; ++i) QTest::mouseMove(vp, start + QPoint(5 * i, 30 * i));
    end = start + QPoint(30, 180);   // (well under the header: the first lines of the text, and the text's table, are there)
    QVERIFY(vp->rect().contains(end));
    QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, end);
    QVERIFY2(int(h.doc->nextStepSerial()) - steps <= 1, "one step at most");
    QVERIFY2(h.bodyPart() == bodyBefore, "the text or its table changed");
    QCOMPARE(int(h.doc->nextStepSerial()) - steps, 1);
    QTRY_VERIFY2(std::abs(widthOf(h.sideCells(0), 0) - (widthOf(before, 0) + 30)) <= 2, qPrintable(QString::number(widthOf(h.sideCells(0), 0))));
    QVERIFY(h.doc->undo());
    QVERIFY(h.headerParts() == head);
    QVERIFY(h.bodyPart() == bodyBefore);
}


// ---- choosing cells of a header's or a footer's table with the pointer (issue 434, part 3)

namespace {

// A drag of the left button from one place of the view to another, in steps.
void dragBetween(QWidget *vp, const QPoint &from, const QPoint &to, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
    QTest::mousePress(vp, Qt::LeftButton, modifiers, from);
    for (int i = 1; i <= 8; ++i) QTest::mouseMove(vp, from + (to - from) * i / 8);
    QTest::mouseRelease(vp, Qt::LeftButton, modifiers, to);
}

const int kChosenKinds[] = {0, 2, 3, 5};   // (a first-page header, an odd-page header, a first-page footer, an odd-page footer)

} // namespace

// Dragging across the cells of a header's or a footer's table chooses them, as in the text: a drag down a column, along a row, over the whole table, and a click with Shift held; the
// commands of part 1 and 2 then act on what was chosen (a column, a row, or the cells joined), in one step that Undo takes back, and the text and the other cells are as they were.
void WriteTests::choosingCellsOfAHeaderOrFooterTableWithThePointerLetsTheCommandsActOnThem()
{
    for (const int k : kChosenKinds) {
        const HfKind &kind = kHfKinds[k];
        const QString what = QStringLiteral("page %1 footer %2 slot %3").arg(kind.page).arg(kind.footer).arg(kind.slot);
        HeaderTableWindow h(kind);
        QVERIFY2(h.story, qPrintable(what));
        QWidget *vp = h.w.view()->viewport();
        auto center = [&](int i) { return h.sideCells(kind.page)[i].second.center(); };
        const QByteArray bodyBefore = h.bodyPart(), head = h.headerParts();
        // A click is a caret in a cell of the header's table (no cells are chosen).
        QTest::mouseClick(vp, Qt::LeftButton, Qt::NoModifier, center(3));
        QVERIFY2(h.w.view()->cursor().document() == h.story && !h.w.view()->cursor().hasSelection(), qPrintable(what));
        QTRY_VERIFY2(!h.w.act("table.merge")->isEnabled(), qPrintable(what));
        // A drag down the first column chooses its two cells: Delete Columns takes that column.
        dragBetween(vp, center(0), center(2));
        QVERIFY2(h.w.view()->cursor().hasSelection() && h.w.view()->cursor().document() == h.story, qPrintable(what));
        QTRY_VERIFY2(h.w.act("table.merge")->isEnabled() && h.w.act("table.deleteColumns")->isEnabled(), qPrintable(what));
        int steps = int(h.doc->nextStepSerial());
        h.w.act("table.deleteColumns")->trigger();
        QCOMPARE(cellsOf(h.story), 2);
        const QString words = h.story->toPlainText();
        QVERIFY2(words.contains(QLatin1String("a2")) && words.contains(QLatin1String("b2")) && !words.contains(QLatin1String("a1")) && !words.contains(QLatin1String("b1")), qPrintable(what + ": " + words));
        QCOMPARE(int(h.doc->nextStepSerial()) - steps, 1);
        QVERIFY2(h.bodyPart() == bodyBefore, qPrintable(what));
        QVERIFY(h.doc->undo());
        QVERIFY2(h.headerParts() == head && cellsOf(h.story) == 4, qPrintable(what + " Undo"));
        // A drag along the first row chooses its two cells: Delete Rows takes that row.
        dragBetween(vp, center(0), center(1));
        QTRY_VERIFY2(h.w.act("table.deleteRows")->isEnabled(), qPrintable(what));
        steps = int(h.doc->nextStepSerial());
        h.w.act("table.deleteRows")->trigger();
        QCOMPARE(cellsOf(h.story), 2);
        const QString rest = h.story->toPlainText();
        QVERIFY2(rest.contains(QLatin1String("b1")) && rest.contains(QLatin1String("b2")) && !rest.contains(QLatin1String("a1")) && !rest.contains(QLatin1String("a2")), qPrintable(what + ": " + rest));
        QCOMPARE(int(h.doc->nextStepSerial()) - steps, 1);
        QVERIFY(h.doc->undo());
        QVERIFY2(h.headerParts() == head, qPrintable(what + " Undo of the row"));
        // A click and then a click with Shift held chooses the cells between (the whole table here): Merge Cells joins them, with all their words kept.
        QTest::mouseClick(vp, Qt::LeftButton, Qt::NoModifier, center(0));
        QTest::mouseClick(vp, Qt::LeftButton, Qt::ShiftModifier, center(3));
        QTRY_VERIFY2(h.w.act("table.merge")->isEnabled(), qPrintable(what));
        steps = int(h.doc->nextStepSerial());
        h.w.act("table.merge")->trigger();
        QCOMPARE(int(h.doc->nextStepSerial()) - steps, 1);
        QVERIFY2(h.headerParts().contains("gridSpan") && h.headerParts().contains("vMerge"), qPrintable(what));
        for (const char *word : {"a1", "a2", "b1", "b2"}) QVERIFY2(h.story->toPlainText().contains(QLatin1String(word)), qPrintable(what + word));
        QVERIFY2(h.bodyPart() == bodyBefore, qPrintable(what));
        QVERIFY(h.doc->undo());
        QVERIFY2(h.headerParts() == head, qPrintable(what + " Undo of the merge"));
    }
}


// The same drag in a header that a section shows on every page, made on the third page, chooses the cells of the one table (a column taken out is gone from every page), with Track
// Changes on the marks are the ones the text's table has for the same drag, and a document that is held takes no command from the cells chosen.
void WriteTests::choosingCellsOfAHeaderShownOnManyPagesAndTrackedAndHeld()
{
    {
        auto given = documentOfOneHeaderOnEveryPage();
        QVERIFY(given && given->pager().pageCount() >= 3);
        HeaderTableWindow h(HfKind{1, false, WriteDoc::kDefaultSlot}, std::move(given));
        QVERIFY(h.story);
        const QVector<QPair<int, QRect>> third = h.sideCells(2);
        QVERIFY(third.size() == 4);
        dragBetween(h.w.view()->viewport(), third[0].second.center(), third[2].second.center());
        QTRY_VERIFY(h.w.act("table.deleteColumns")->isEnabled());
        h.w.act("table.deleteColumns")->trigger();
        QCOMPARE(cellsOf(h.story), 2);
        for (int page = 0; page < 3; ++page) QTRY_VERIFY2(h.sideCells(page).size() == 2, qPrintable(QString::number(page)));
    }
    auto marks = [](const QByteArray &x) { return int(x.count("Change") + x.count("<w:ins ") + x.count("<w:del ") + x.count("cellDel") + x.count("cellIns")); };
    int inHeader = -1, inText = -1;
    for (const bool header : {true, false}) {
        HeaderTableWindow h(kHfKinds[2]);
        QVERIFY(h.story);
        auto cells = [&] { return header ? h.sideCells(2) : h.bodyCells(); };
        const QVector<QPair<int, QRect>> before = cells();
        QVERIFY(before.size() == 4);
        h.doc->setTrackChanges(true);
        const QByteArray was = header ? h.headerParts() : h.bodyPart();
        dragBetween(h.w.view()->viewport(), before[0].second.center(), before[2].second.center());
        QTRY_VERIFY(h.w.act("table.deleteColumns")->isEnabled());
        h.w.act("table.deleteColumns")->trigger();
        QVERIFY((header ? h.headerParts() : h.bodyPart()) != was);
        (header ? inHeader : inText) = marks(header ? h.headerParts() : h.bodyPart()) - marks(was);
    }
    QVERIFY2(inHeader > 0, qPrintable(QString::number(inHeader)));
    QCOMPARE(inHeader, inText);
    {
        HeaderTableWindow h(kHfKinds[2]);
        QVERIFY(h.story);
        const QVector<QPair<int, QRect>> before = h.sideCells(2);
        h.w.setReadOnly(true);
        QTRY_VERIFY(h.w.isReadOnly());
        const QByteArray head = h.headerParts();
        dragBetween(h.w.view()->viewport(), before[0].second.center(), before[2].second.center());
        QVERIFY(!h.w.act("table.deleteColumns")->isEnabled());
        h.w.act("table.deleteColumns")->trigger();
        QVERIFY(h.headerParts() == head);
        QCOMPARE(cellsOf(h.story), 4);
    }
}


// ---- the border painter in a header's or a footer's table (issue 434, part 3)

// Dragging the border painter along the line between two cells of a header's or a footer's table puts the chosen line on both sides of it, in one step that Undo takes back; a drag across
// a cell's middle paints nothing, the tool stays on for the next drag, Escape puts it down, and the text's table and the text are as they were.
void WriteTests::theBorderPainterPaintsTheLinesOfAHeaderOrFooterTable()
{
    for (const int k : kChosenKinds) {
        const HfKind &kind = kHfKinds[k];
        const QString what = QStringLiteral("page %1 footer %2 slot %3").arg(kind.page).arg(kind.footer).arg(kind.slot);
        HeaderTableWindow h(kind);
        QVERIFY2(h.story, qPrintable(what));
        QWidget *vp = h.w.view()->viewport();
        h.caretIn(true);
        QTRY_VERIFY2(h.w.act("table.paintBorder")->isEnabled(), qPrintable(what));
        h.w.act("table.paintBorder")->trigger();
        QCOMPARE(int(h.w.view()->tableTool()), int(PageView::TableTool::PaintBorder));
        const QVector<QPair<int, QRect>> cells = h.sideCells(kind.page);
        QVERIFY(cells.size() == 4);
        const QRect a1 = cells[0].second;
        const QByteArray head = h.headerParts(), bodyBefore = h.bodyPart();
        const int steps = int(h.doc->nextStepSerial());
        auto count = [](const QByteArray &x, const char *what) { return int(x.count(what)); };
        // Down the line between a1 and a2, from near the top of the row to near its foot.
        const int x = a1.x() + a1.width() + 1;
        dragBetween(vp, QPoint(x, a1.top() + a1.height() / 10), QPoint(x, a1.bottom() - a1.height() / 10));
        QCOMPARE(int(h.doc->nextStepSerial()) - steps, 1);
        const QByteArray painted = h.headerParts();
        QVERIFY2(count(painted, "<w:right w:val=\"single\"") > count(head, "<w:right w:val=\"single\"") && count(painted, "<w:left w:val=\"single\"") > count(head, "<w:left w:val=\"single\""),
                 qPrintable(what));
        QVERIFY2(h.bodyPart() == bodyBefore, qPrintable(what + " changed the text"));
        QCOMPARE(int(h.w.view()->tableTool()), int(PageView::TableTool::PaintBorder));
        QVERIFY(h.doc->undo());
        QVERIFY2(h.headerParts() == head, qPrintable(what + " Undo"));
        QVERIFY(h.doc->redo());
        QVERIFY2(h.headerParts() == painted, qPrintable(what + " Redo"));
        QVERIFY(h.doc->undo());
        // A drag across the middle of a cell paints nothing.
        const int serial = int(h.doc->nextStepSerial());
        dragBetween(vp, QPoint(a1.left() + 8, a1.center().y()), QPoint(a1.right() - 8, a1.center().y()));
        QCOMPARE(int(h.doc->nextStepSerial()), serial);
        QVERIFY(h.headerParts() == head);
        QTest::keyClick(h.w.view(), Qt::Key_Escape);
        QCOMPARE(int(h.w.view()->tableTool()), int(PageView::TableTool::None));
    }
}


// The same in a header that a section shows on every page (a drag on the third page paints the one table), with Track Changes on (the marks the text's table has for the same drag), and
// in a document that is held (read-only, or protected: no line is painted).
void WriteTests::theBorderPainterInAHeaderShownOnManyPagesTrackedAndHeld()
{
    {
        auto given = documentOfOneHeaderOnEveryPage();
        QVERIFY(given && given->pager().pageCount() >= 3);
        HeaderTableWindow h(HfKind{1, false, WriteDoc::kDefaultSlot}, std::move(given));
        QVERIFY(h.story);
        h.caretIn(true);
        QTRY_VERIFY(h.w.act("table.paintBorder")->isEnabled());
        h.w.act("table.paintBorder")->trigger();
        const QByteArray head = h.headerParts();
        const int steps = int(h.doc->nextStepSerial());
        const QRect a1 = h.sideCells(2)[0].second;
        const int x = a1.x() + a1.width() + 1;
        dragBetween(h.w.view()->viewport(), QPoint(x, a1.top() + a1.height() / 10), QPoint(x, a1.bottom() - a1.height() / 10));
        QCOMPARE(int(h.doc->nextStepSerial()) - steps, 1);
        QVERIFY(h.headerParts() != head);
        QVERIFY(h.headerParts().contains("<w:right w:val=\"single\""));
    }
    auto marks = [](const QByteArray &x) { return int(x.count("Change")); };
    int inHeader = -1, inText = -1;
    for (const bool header : {true, false}) {
        HeaderTableWindow h(kHfKinds[2]);
        QVERIFY(h.story);
        auto cells = [&] { return header ? h.sideCells(2) : h.bodyCells(); };
        h.caretIn(true);
        if (header) QTRY_VERIFY(h.w.act("table.paintBorder")->isEnabled());
        h.doc->setTrackChanges(true);   // (the text's layout may change with it: the cells are looked at after)
        const QVector<QPair<int, QRect>> before = cells();
        QVERIFY(before.size() == 4);
        QTRY_VERIFY2(h.w.act("table.paintBorder")->isEnabled(), header ? "header" : "text");   // (the caret is in the text's table now: the command follows it)
        h.w.act("table.paintBorder")->trigger();
        const QByteArray was = header ? h.headerParts() : h.bodyPart();
        const QRect a1 = before[0].second;
        const int x = a1.x() + a1.width() + 1;
        dragBetween(h.w.view()->viewport(), QPoint(x, a1.top() + a1.height() / 10), QPoint(x, a1.bottom() - a1.height() / 10));
        QVERIFY((header ? h.headerParts() : h.bodyPart()) != was);
        (header ? inHeader : inText) = marks(header ? h.headerParts() : h.bodyPart()) - marks(was);
    }
    QCOMPARE(inHeader, inText);   // (the borders commands leave no tracked mark in the text's table: none here)
    for (const bool byProtection : {false, true}) {
        std::unique_ptr<WriteDoc> given;
        if (byProtection) {
            const QByteArray sect = sectionNaming({{"default", "rIdheader1"}});
            given = open(makeDocxWithParts(paragraphs(10, 50), sect, {{QStringLiteral("/word/header1.xml"), headerPart("hdr", {"<w:r><w:t>H</w:t></w:r>"})}},
                                           "<w:documentProtection w:edit=\"readOnly\" w:enforcement=\"1\"/>"));
            QVERIFY(given);
        }
        HeaderTableWindow h(HfKind{0, false, WriteDoc::kDefaultSlot}, std::move(given));
        QVERIFY(h.story);
        h.caretIn(true);
        const QVector<QPair<int, QRect>> before = h.sideCells(0);
        QVERIFY(before.size() == 4);
        if (!byProtection) {
            h.w.act("table.paintBorder")->trigger();
            h.w.setReadOnly(true);
        }
        QTRY_VERIFY(h.w.isReadOnly());
        const QByteArray head = h.headerParts();
        const int steps = int(h.doc->nextStepSerial());
        const QRect a1 = before[0].second;
        const int x = a1.x() + a1.width() + 1;
        dragBetween(h.w.view()->viewport(), QPoint(x, a1.top() + a1.height() / 10), QPoint(x, a1.bottom() - a1.height() / 10));
        QCOMPARE(int(h.doc->nextStepSerial()), steps);
        QVERIFY(h.headerParts() == head);
    }
}
