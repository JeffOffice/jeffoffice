#include "core/chartobject.h"
#include "io/importers.h"
#include "wml/htmlguard.h"
#include "app/uistyle.h"
#include "app/mergefiles.h"
#include "app/printpage.h"

#include "app/editor.h"
#include "app/printsides.h"
#include "io/jpubfile.h"
#include "io/pubimport.h"
#include "io/zip.h"
#include "doc/doc.h"
#include "odt/odt.h"
#include "office/package.h"
#include "render/renderer.h"
#include "text/textprops.h"

#include <optional>
#include <QBuffer>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QImageWriter>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QFontMetricsF>
#include <QLocale>
#include <QDateTime>
#include <QPrinter>
#include <QRegularExpression>
#include <QPointer>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QStringDecoder>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextDocumentFragment>
#include <QXmlStreamReader>
#include "app/plaintext.h"
#include "text/textengine.h"

namespace jp {

static QString rtfToText(const QByteArray &rtf)
{
    // Plain-text extraction: drop groups like fonttbl/colortbl and control words.
    QString out;
    int depth = 0, skipDepth = -1;
    for (int i = 0; i < rtf.size(); ++i) {
        const char c = rtf[i];
        if (c == '{') { ++depth; continue; }
        if (c == '}') { if (depth == skipDepth) skipDepth = -1; --depth; continue; }
        if (skipDepth >= 0) continue;
        if (c == '\\') {
            QByteArray word;
            int j = i + 1;
            if (j < rtf.size() && rtf[j] == '\'') {
                const int v = rtf.mid(j + 1, 2).toInt(nullptr, 16);
                out += QString::fromLatin1(QByteArray(1, char(v)));
                i = j + 2;
                continue;
            }
            if (j < rtf.size() && !isalpha(uchar(rtf[j]))) { if (rtf[j] == '\\' || rtf[j] == '{' || rtf[j] == '}') out += QChar(rtf[j]); i = j; continue; }
            while (j < rtf.size() && isalpha(uchar(rtf[j]))) word += rtf[j++];
            while (j < rtf.size() && (isdigit(uchar(rtf[j])) || rtf[j] == '-')) ++j;
            if (j < rtf.size() && rtf[j] == ' ') ++j;
            i = j - 1;
            if (word == "par" || word == "line") out += '\n';
            else if (word == "tab") out += '\t';
            else if (word == "fonttbl" || word == "colortbl" || word == "stylesheet" || word == "info" || word == "pict" || word == "header" || word == "footer") skipDepth = depth;
            continue;
        }
        if (c == '\r' || c == '\n') continue;
        out += QChar(uchar(c));
    }
    return out.trimmed();
}

bool isInsertableTextSuffix(const QString &suffix)
{
    return suffix == "txt" || suffix == "html" || suffix == "htm" || suffix == "rtf" || suffix == "md" || suffix == "docx" || suffix == "doc" || suffix == "odt";
}

bool loadTextFileInto(QTextDocument *doc, const QString &path, QString *problem, QString *note)
{
    const QString name = QFileInfo(path).fileName();
    QByteArray data;
    QString why;
    if (!office::readWholeFile(path, &data, &why, kMaxTextFileBytes)) {
        if (problem)
            *problem = QFileInfo(path).size() > kMaxTextFileBytes
                ? QCoreApplication::translate("Importers", "\"%1\" is larger than the %2 MB of text JeffPub puts in at once, so none of it was inserted.").arg(name).arg(kMaxTextFileBytes >> 20)
                : QCoreApplication::translate("Importers", "\"%1\" couldn't be read, so nothing was inserted.\n%2").arg(name, why);
        return false;
    }
    const QString suffix = QFileInfo(path).suffix().toLower();
    QString docxHtml;
    bool unreadable = false;
    int left = 0;
    bool readerLeftOut = false;
    QTextDocumentFragment fragment;
    // (a .doc or .odt is made into the package of a .docx by the repository's own readers, and goes on as a .docx does)
    const bool packaged = suffix == "docx" || suffix == "doc" || suffix == "odt";
    if (packaged) {
        QByteArray package = data;
        if (suffix == "doc") {
            office::wml::ReadNotes notes;
            package = office::doc::toDocxPackage(data, &why, &notes);
            readerLeftOut = notes.leftOut;
        } else if (suffix == "odt") {
            QStringList notes;
            package = office::odt::toDocxPackage(data, &why, &notes);
            readerLeftOut = !notes.isEmpty();
        }
        if (package.isEmpty() && !why.isEmpty()) {
            if (problem) *problem = QCoreApplication::translate("Importers", "\"%1\" couldn't be read, so nothing was inserted.\n%2").arg(name, why);
            return false;
        }
        bool cut = false;
        docxHtml = docxToHtml(package, &left, &cut);
        readerLeftOut = readerLeftOut || cut;
        unreadable = docxHtml.isEmpty();
        const office::wml::GuardedHtml guarded = office::wml::guardHtml(docxHtml);
        if (guarded.refusal != office::wml::HtmlRefusal::None) {
            if (problem) *problem = QCoreApplication::translate("Importers", "\"%1\" couldn't be read, so nothing was inserted.\n%2").arg(name, office::wml::htmlRefusalText(guarded.refusal));
            return false;
        }
        fragment = QTextDocumentFragment::fromHtml(guarded.html);
        if (!unreadable && fragment.toPlainText().trimmed().isEmpty()) {
            if (problem) *problem = QCoreApplication::translate("Importers", "No text was found in \"%1\", so nothing was inserted.").arg(name);
            return false;
        }
    } else if (suffix == "rtf") {
        unreadable = !data.trimmed().startsWith("{\\rtf");
    }
    if (unreadable) {
        if (problem) *problem = QCoreApplication::translate("Importers", "\"%1\" isn't a document JeffPub can read, so nothing was inserted.").arg(name);
        return false;
    }
    QTextCursor c(doc);
    c.movePosition(QTextCursor::End);
    if (packaged) {
        c.insertFragment(fragment);
    } else if (suffix == "html" || suffix == "htm") {
        const office::wml::GuardedHtml guarded = office::wml::guardHtml(data);
        if (guarded.refusal != office::wml::HtmlRefusal::None) {
            if (problem) *problem = QCoreApplication::translate("Importers", "\"%1\" couldn't be read, so nothing was inserted.\n%2").arg(name, office::wml::htmlRefusalText(guarded.refusal));
            return false;
        }
        c.insertFragment(QTextDocumentFragment::fromHtml(guarded.html));
    } else if (suffix == "md") {
        QTextDocument tmp;
        tmp.setMarkdown(QString::fromUtf8(data));
        c.insertFragment(QTextDocumentFragment(&tmp));
    } else if (suffix == "rtf") {
        c.insertText(rtfToText(data));
    } else {
        QStringDecoder dec(QStringConverter::Utf8);
        QString text = dec.decode(data);
        if (dec.hasError()) text = QString::fromLatin1(data);
        c.insertText(text);
    }
    if (note) {
        note->clear();
        if (left > 0)
            *note = QCoreApplication::translate("Importers", "%n picture, table, list, comment, or note in \"%1\" was left out or came in as plain text.",
                                                "", left).arg(name);
        if (readerLeftOut) {
            if (!note->isEmpty()) *note += QLatin1Char(' ');
            *note += QCoreApplication::translate("Importers", "Some parts of \"%1\" could not be read and were left out.").arg(name);
        }
    }
    return true;
}

// ---------------- mail merge ----------------
// Freeze merge fields in these items to one record's values: text fields
// become plain text, picture fields load the record's picture.
static void freezeMergeFields(Document &out, const MergeSource &src, const ItemList &items, int rec)
{
    FieldContext ctx;
    ctx.doc = &out;
    ctx.mergeRecord = rec;
    walkItems(items, [&](const ItemPtr &it) {
        QStringList stories;
        if (it->type() == ItemType::Text) stories << static_cast<TextItem *>(it.get())->storyId;
        if (it->type() == ItemType::Shape) stories << static_cast<ShapeItem *>(it.get())->storyId;
        if (it->type() == ItemType::Table) for (const auto &c : static_cast<TableItem *>(it.get())->cells) stories << c.storyId << c.storyId2;
        if (it->type() == ItemType::Picture && it->name.startsWith("merge:")) {
            const QString file = src.value(rec, it->name.mid(6));
            const QString path = QDir::cleanPath(QDir(QFileInfo(src.path).absolutePath()).absoluteFilePath(file));
            const QByteArray bytes = !file.isEmpty() && out.mayFollow(path) ? readPictureBytes(path) : QByteArray();
            if (!bytes.isEmpty()) {
                auto *pic = static_cast<PictureItem *>(it.get());
                pic->imageId = out.addImage(bytes, QFileInfo(file).suffix().toLower(), path);
                pic->fitImage(out.imageSize(pic->imageId), true);
            }
            it->name.clear();
        }
        for (const QString &sid : stories) {
            QTextDocument *d = out.storyDoc(sid);
            if (!d) continue;
            for (QTextBlock b = d->begin(); b.isValid(); b = b.next()) {
                QVector<QPair<int, QString>> fields;
                for (auto fi = b.begin(); !fi.atEnd(); ++fi) {
                    const QString code = fi.fragment().charFormat().stringProperty(tp::Field);
                    if (code.startsWith("merge")) fields << qMakePair(fi.fragment().position(), code);
                }
                for (int k = fields.size() - 1; k >= 0; --k) {
                    QTextCursor c(d);
                    c.setPosition(fields[k].first);
                    c.setPosition(fields[k].first + 1, QTextCursor::KeepAnchor);
                    QTextCharFormat cf = c.charFormat();
                    cf.clearProperty(tp::Field);
                    c.insertText(ctx.resolve(fields[k].second, cf.stringProperty(tp::Language)), cf);
                }
            }
        }
    });
}

// Replace merge fields with each record's values in a copy of the
// publication: every page once per record, or, with a catalog area, the
// catalog page once per pageful of records with a record in each cell.
// A copy of the publication as it is now, kept in memory: the links that are
// followed stay followed, and the others are not touched.
static std::unique_ptr<Document> copyOfPublication(const Document &src, QString *err)
{
    auto copy = publicationFromBytes(publicationBytes(src, QImage()), err, src.folder);
    if (!copy) return nullptr;
    copy->fromFile = src.fromFile;
    copy->allowedFolders = src.allowedFolders;
    for (auto it = src.images.cbegin(); it != src.images.cend(); ++it) {
        const auto mine = copy->images.find(it.key());
        if (mine != copy->images.end() && mine->linked && it->followed) mine->followed = true;
    }
    copy->refreshLinks();
    return copy;
}

std::unique_ptr<Document> mergeToNewPublication(const Document &src, const QVector<int> *only)
{
    QString err;
    auto out = copyOfPublication(src, &err);
    if (!out) return Document::blank(src.pageSize());
    out->pages.clear();
    out->catalog = CatalogArea();
    auto tmpl = copyOfPublication(src, &err);
    const QVector<int> records = only ? *only : src.merge.includedRows();
    auto copyPage = [&](const Page &pg) {
        auto np = out->addPage(-1, pg.masterId);
        np->background = pg.background;
        np->guides = pg.guides;
        np->title = pg.title;
        return np;
    };
    int workbooksLeft = 0;   // (copies that could not keep the workbook of their chart: the window says so when it shows the new publication)
    if (src.catalog.isActive()) {
        const CatalogArea &cat = src.catalog;
        const int n = cat.perPage();
        for (const auto &pg : tmpl->pages) {
            const bool catalogPage = pg->id == cat.pageId;
            if (!catalogPage) {
                auto np = copyPage(*pg);
                {
                    const ItemList clones = out->cloneItems(pg->items);
                    for (const auto &it : clones) np->items.push_back(it);
                    workbooksLeft += copyKeptCharts(*out, *pg, *np, pg->items, clones);
                }
                continue;
            }
            for (int first = 0; first < std::max<qsizetype>(1, records.size()); first += n) {
                auto np = copyPage(*pg);
                ItemList fixed;
                for (const auto &it : pg->items)
                    if (!cat.inTemplate(it->bounds())) fixed.push_back(it);
                {
                    const ItemList clones = out->cloneItems(fixed);
                    for (const auto &it : clones) np->items.push_back(it);
                    workbooksLeft += copyKeptCharts(*out, *pg, *np, fixed, clones);
                }
                for (int k = 0; k < n && first + k < records.size(); ++k) {
                    const QPointF d = cat.cell(k).topLeft() - cat.cell(0).topLeft();
                    ItemList inCell;
                    for (const auto &it : pg->items)
                        if (cat.inTemplate(it->bounds())) inCell.push_back(it);
                    const ItemList cell = out->cloneItems(inCell);
                    for (const auto &c : cell) c->moveBy(d.x(), d.y());
                    freezeMergeFields(*out, src.merge, cell, records[first + k]);
                    for (const auto &c : cell) np->items.push_back(c);
                    workbooksLeft += copyKeptCharts(*out, *pg, *np, inCell, cell);
                }
            }
        }
    } else {
        for (int rec : records) {
            const int before = out->pages.size();
            for (const auto &pg : tmpl->pages) {
                auto np = copyPage(*pg);
                {
                    const ItemList clones = out->cloneItems(pg->items);
                    for (const auto &it : clones) np->items.push_back(it);
                    workbooksLeft += copyKeptCharts(*out, *pg, *np, pg->items, clones);
                }
            }
            for (int p = before; p < out->pages.size(); ++p) freezeMergeFields(*out, src.merge, out->pages[p]->items, rec);
        }
    }
    out->merge = MergeSource();
    out->chartWorkbooksNotKept = workbooksLeft;
    if (out->pages.isEmpty()) out->addPage();
    out->props.title = QCoreApplication::translate("Import", "%1 (merged)").arg(src.props.title);
    return out;
}

void mergeToFiles(QWidget *parent, Editor *ed)
{
    if (refuseWhileMergeFilesRun(parent)) return;
    const Document &d = *ed->doc();
    if (d.merge.isEmpty()) {
        jp::plainInformation(parent, QCoreApplication::translate("Import", "Save Each as a File"), QCoreApplication::translate("Import", "Select a recipient list first."));
        return;
    }
    const QVector<int> rows = d.merge.includedRows();
    if (rows.isEmpty()) {
        jp::plainInformation(parent, QCoreApplication::translate("Import", "Save Each as a File"), QCoreApplication::translate("Import", "No recipient is included."));
        return;
    }
    MergeFilesKinds kinds;
    kinds.ownLabel = QCoreApplication::translate("Import", "Publication (.jpub)");
    kinds.ownExtension = QStringLiteral(".jpub");
    kinds.canPdf = false;
    MergeFilesChoice choice;
    const QString file = ed->filePath();
    const QString start = file.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) : QFileInfo(file).absolutePath();
    if (!mergeFilesDialog(parent, d.merge, rows, kinds, start, &choice)) return;
    const QStringList names = mergeFileNames(d.merge, rows, choice.pattern, kinds.ownExtension);
    if (!confirmMergeFiles(parent, choice.folder, names)) return;
    // Nothing the run holds is a bare pointer to the editor or the publication: the editor is guarded, and the run stops before the next file when it is gone, holds another publication, or the
    // publication was changed (every file is made from the publication as it was when the person chose Save).
    QPointer<Editor> guarded(ed);
    const Document *const same = ed->doc();
    const int step = ed->undoStack()->index();
    runMergeFiles(parent, choice.folder, rows, names, [guarded, same, folder = choice.folder](int row, const QString &path, QString *why) {
        if (!guarded || guarded->doc() != same) {
            *why = QCoreApplication::translate("Import", "The publication is gone.");
            return false;
        }
        const QVector<int> one{row};
        auto merged = mergeToNewPublication(*guarded->doc(), &one);
        if (!merged) { *why = QCoreApplication::translate("Import", "The publication can't be made."); return false; }
        const QByteArray bytes = publicationBytes(*merged, QImage(), folder);
        if (bytes.isEmpty()) { *why = QCoreApplication::translate("Import", "The publication can't be made."); return false; }
        return writeMergeFile(path, bytes, why);
    }, [guarded, same, step] { return guarded && guarded->doc() == same && guarded->undoStack()->index() == step; });
}

void mergeToEmailFiles(QWidget *parent, Editor *ed)
{
    const Document &d = *ed->doc();
    if (d.merge.isEmpty()) {
        jp::plainInformation(parent, QCoreApplication::translate("Import", "Merge to Email"), QCoreApplication::translate("Import", "Select a recipient list first."));
        return;
    }
    QDialog dlg(parent);
    dlg.setWindowTitle(QCoreApplication::translate("Import", "Merge to Email"));
    auto *form = new QFormLayout(&dlg);
    auto *to = new QComboBox(&dlg);
    to->addItems(d.merge.fields);
    for (int i = 0; i < d.merge.fields.size(); ++i)
        if (d.merge.fields[i].contains("mail", Qt::CaseInsensitive)) to->setCurrentIndex(i);
    auto *subject = new QLineEdit(d.props.title.isEmpty() ? ed->displayName() : d.props.title, &dlg);
    form->addRow(QCoreApplication::translate("Import", "To"), to);
    form->addRow(QCoreApplication::translate("Import", "Subject"), subject);
    form->addRow(new QLabel(QCoreApplication::translate("Import", "JeffPub creates one ready-to-send email file (.eml) per recipient, with the publication as an inline picture.\n"
                                                                    "Open them with your email program to send."), &dlg));
    auto *bb = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    form->addRow(bb);
    QObject::connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted) return;
    const QString dir = QFileDialog::getExistingDirectory(parent, QCoreApplication::translate("Import", "Save Email Files To"));
    if (dir.isEmpty()) return;
    PaintContext ctx;
    ctx.doc = &d;
    ctx.cache = &ed->cache();
    ctx.opt.output = true;
    int n = 0;
    for (int rec : d.merge.includedRows()) {
        ctx.opt.mergeRecord = rec;
        const QImage img = Renderer::renderToImage(ctx, 0, 1.5);
        QByteArray png;
        QBuffer b(&png);
        b.open(QIODevice::WriteOnly);
        img.save(&b, "PNG");
        const QString addr = d.merge.value(rec, to->currentText());
        QString eml;
        eml += "To: " + addr + "\r\n";
        eml += "Subject: " + subject->text() + "\r\n";
        eml += "X-Unsent: 1\r\nMIME-Version: 1.0\r\n";
        eml += "Content-Type: multipart/related; boundary=\"jp79\"\r\n\r\n";
        eml += "--jp79\r\nContent-Type: text/html; charset=utf-8\r\n\r\n<html><body><img src=\"cid:page1\" alt=\"\"></body></html>\r\n";
        eml += "--jp79\r\nContent-Type: image/png\r\nContent-Transfer-Encoding: base64\r\nContent-ID: <page1>\r\n\r\n";
        const QByteArray b64 = png.toBase64();
        for (int i = 0; i < b64.size(); i += 76) eml += QString::fromLatin1(b64.mid(i, 76)) + "\r\n";
        eml += "--jp79--\r\n";
        QString safe = addr.isEmpty() ? QStringLiteral("recipient-%1").arg(rec + 1) : addr;
        safe.replace(QRegularExpression("[^A-Za-z0-9@._-]"), "_");
        QFile f(QDir(dir).filePath(safe + ".eml"));
        if (f.open(QIODevice::WriteOnly)) { f.write(eml.toUtf8()); ++n; }
    }
    jp::plainInformation(parent, QCoreApplication::translate("Import", "Merge to Email"), QCoreApplication::translate("Import", "Created %n email file(s) in %1.", nullptr, n).arg(dir));
}

std::unique_ptr<Document> loadAnyPublication(const QString &path, QString *error, qint64 most)
{
    QByteArray bytes;
    if (!office::readWholeFile(path, &bytes, error, most)) return nullptr;
    if (isPublisherFile(bytes)) return importPublisher(bytes, error);
    return publicationFromBytes(bytes, error, QFileInfo(path).absolutePath());
}

// ---------------- printing ----------------
PrinterMarks PrinterMarks::fromJson(const QJsonObject &o)
{
    PrinterMarks m;
    m.crop = o.value("cropMarks").toBool();
    m.bleed = o.value("bleedMarks").toBool();
    m.registration = o.value("registration").toBool();
    m.density = o.value("densityBars").toBool();
    m.colorBars = o.value("colorBars").toBool();
    m.jobInfo = o.value("jobInfo").toBool();
    return m;
}

QString plateName(int plate, const Document *doc)
{
    static const char *names[] = {QT_TRANSLATE_NOOP("Import", "Cyan"), QT_TRANSLATE_NOOP("Import", "Magenta"), QT_TRANSLATE_NOOP("Import", "Yellow"),
                                  QT_TRANSLATE_NOOP("Import", "Black")};
    if (plate >= 4 && doc) return doc->print.spotName(plate - 4);
    return QCoreApplication::translate("Import", names[std::clamp(plate, 0, 3)]);
}

double spotAmount(const QColor &c, const QColor &spot)
{
    // A tint mixes the spot color with white: every channel the same share
    // of the way to white.
    const int sc[3] = {spot.red(), spot.green(), spot.blue()}, cc[3] = {c.red(), c.green(), c.blue()};
    double t = -1;
    for (int k = 0; k < 3; ++k) {
        if (255 - sc[k] < 8) {
            if (std::abs(cc[k] - 255) > 8) return -1;
            continue;
        }
        const double tk = double(cc[k] - sc[k]) / (255 - sc[k]);
        if (t < 0) t = tk;
        else if (std::abs(tk - t) > 0.04) return -1;
    }
    if (t < 0) t = 0;   // white spot color
    if (t < -0.02 || t > 0.98) return -1;
    return 1 - std::clamp(t, 0.0, 1.0);
}

QImage separationPlate(const QImage &rgb, int plate)
{
    const QImage src = rgb.convertToFormat(QImage::Format_RGB32);
    QImage out(src.size(), QImage::Format_Grayscale8);
    out.setDotsPerMeterX(src.dotsPerMeterX());
    out.setDotsPerMeterY(src.dotsPerMeterY());
    for (int y = 0; y < src.height(); ++y) {
        const QRgb *in = reinterpret_cast<const QRgb *>(src.constScanLine(y));
        uchar *o = out.scanLine(y);
        for (int x = 0; x < src.width(); ++x) {
            // Naive RGB to CMYK with full black generation.
            const double r = qRed(in[x]) / 255.0, g = qGreen(in[x]) / 255.0, b = qBlue(in[x]) / 255.0;
            const double k = 1 - std::max({r, g, b});
            double ink = k;
            if (plate < 3) {
                const double ch = plate == 0 ? r : plate == 1 ? g : b;
                ink = k >= 0.999 ? 0 : (1 - ch - k) / (1 - k);
            }
            o[x] = uchar(std::lround(255 * (1 - std::clamp(ink, 0.0, 1.0))));
        }
    }
    return out;
}

void drawPrinterMarks(QPainter *p, const QRectF &page, const PrinterMarks &m, const QString &jobInfo)
{
    p->save();
    p->setRenderHint(QPainter::Antialiasing);
    const QPen hair(Qt::black, 0.3);
    // On a separation plate every swatch shows that plate's ink.
    auto ink = [&](const QColor &c) {
        if (m.plate < 0) return c;
        QImage px(1, 1, QImage::Format_RGB32);
        px.setPixel(0, 0, c.rgb());
        const int g = qGray(separationPlate(px, std::min(m.plate, 3)).pixel(0, 0));
        return QColor(g, g, g);
    };
    const QRectF bleed = page.adjusted(-m.bleedSize, -m.bleedSize, m.bleedSize, m.bleedSize);
    auto corners = [&](const QRectF &r, double off, double len) {
        for (const QPointF &c : {r.topLeft(), r.topRight(), r.bottomLeft(), r.bottomRight()}) {
            const double sx = c.x() == r.left() ? -1 : 1, sy = c.y() == r.top() ? -1 : 1;
            p->drawLine(QPointF(c.x() + sx * off, c.y()), QPointF(c.x() + sx * (off + len), c.y()));
            p->drawLine(QPointF(c.x(), c.y() + sy * off), QPointF(c.x(), c.y() + sy * (off + len)));
        }
    };
    if (m.crop) {
        // Trim lines start beyond the bleed so they never print on the page.
        p->setPen(QPen(Qt::black, 0.5));
        corners(page, m.bleedSize + 3, 18);
    }
    if (m.bleed) {
        // Short lines at the bleed edge, offset from the crop marks.
        p->setPen(QPen(Qt::black, 0.3, Qt::DashLine));
        corners(bleed, 3, 9);
    }
    if (m.registration) {
        // A target with crosshairs centered on each side.
        p->setPen(hair);
        const double r = 5, d = m.bleedSize + 3 + 18 + 4;
        for (const QPointF &c : {QPointF(page.center().x(), page.top() - d), QPointF(page.center().x(), page.bottom() + d),
                                 QPointF(page.left() - d, page.center().y()), QPointF(page.right() + d, page.center().y())}) {
            p->setBrush(Qt::NoBrush);
            p->drawEllipse(c, r, r);
            p->drawEllipse(c, r * 0.5, r * 0.5);
            p->drawLine(c - QPointF(r * 1.6, 0), c + QPointF(r * 1.6, 0));
            p->drawLine(c - QPointF(0, r * 1.6), c + QPointF(0, r * 1.6));
        }
    }
    const double barY = page.top() - m.bleedSize - 3 - 18;   // swatches sit level with the crop marks
    const double sw = 11;
    if (m.density) {
        // Gray steps from 0 to 100 percent, along the top left.
        p->setPen(hair);
        for (int i = 0; i <= 10; ++i) {
            const int g = 255 - i * 255 / 10;
            p->setBrush(ink(QColor(g, g, g)));
            p->drawRect(QRectF(page.left() + 24 + i * sw, barY, sw, sw));
        }
    }
    if (m.colorBars) {
        // Process and overprint colors, then 50 percent tints, along the top right.
        const QList<QColor> cols{QColor(0, 174, 239), QColor(236, 0, 140), QColor(255, 242, 0), Qt::black,
                                 QColor(237, 28, 36), QColor(0, 166, 81), QColor(46, 49, 146),
                                 QColor(128, 215, 247), QColor(246, 128, 198), QColor(255, 249, 128), QColor(128, 128, 128)};
        p->setPen(hair);
        const double x0 = page.right() - 24 - cols.size() * sw;
        for (int i = 0; i < cols.size(); ++i) {
            p->setBrush(ink(cols[i]));
            p->drawRect(QRectF(x0 + i * sw, barY, sw, sw));
        }
    }
    if (m.jobInfo && !jobInfo.isEmpty()) {
        QFont f(QStringLiteral("Arimo"));
        f.setPointSizeF(6.5);
        p->setFont(f);
        p->setPen(Qt::black);
        // Left of the bottom registration mark.
        const QRectF box(page.left() + 24, page.bottom() + m.bleedSize + 6, page.width() / 2 - 24 - 14, 12);
        p->drawText(box, Qt::AlignLeft | Qt::AlignTop, QFontMetricsF(f).elidedText(jobInfo, Qt::ElideRight, box.width()));
    }
    p->restore();
}

void renderPlateInto(QPainter *p, const PaintContext &ctx, int page, int plate)
{
    // Spot colors and their tints print on their own plates and are knocked
    // out of the process plates. Text is laid out afresh so its colors go
    // through the filter too.
    const Document *d = ctx.doc;
    const QVector<QColor> spots = d->print.usesSpots() ? d->print.spotColors : QVector<QColor>{};
    PaintContext pc = ctx;
    LayoutCache plateCache;
    std::optional<ColorFilterScope> filter;
    pc.cache = &plateCache;
    if (plate >= 4) {
        const QColor spot = spots.value(plate - 4);
        filter.emplace([spot](const QColor &c) {
            const double a = spotAmount(c, spot);
            return a < 0 ? QColor(255, 255, 255, c.alpha()) : QColor::fromRgbF(float(1 - a), float(1 - a), float(1 - a), c.alphaF());
        });
        pc.opt.skipPictures = true;
    } else if (!spots.isEmpty()) {
        filter.emplace([spots](const QColor &c) {
            for (const QColor &s : spots)
                if (spotAmount(c, s) > 0) return QColor(255, 255, 255, c.alpha());
            return c;
        });
    }
    Renderer::paintPage(p, pc, page);
}

QImage renderPlate(const Document &doc, int page, int plate, double dpi)
{
    const QSizeF ps = doc.pageSize();
    QImage img(QSize(int(std::ceil(ps.width() * dpi / 72)), int(std::ceil(ps.height() * dpi / 72))), QImage::Format_RGB32);
    img.fill(Qt::white);
    QPainter ip(&img);
    ip.setRenderHint(QPainter::Antialiasing);
    ip.scale(dpi / 72, dpi / 72);
    PaintContext ctx;
    ctx.doc = &doc;
    LayoutCache cache;
    ctx.cache = &cache;
    ctx.opt.output = true;
    renderPlateInto(&ip, ctx, page, plate);
    ip.end();
    return separationPlate(img, std::min(plate, 3));
}

QVector<int> parsePageList(const QString &text, int pageCount)
{
    QVector<int> out;
    QSet<int> seen;
    for (const QString &part : text.split(QRegularExpression(QStringLiteral("[,;]")), Qt::SkipEmptyParts)) {
        const QStringList ends = part.split(QLatin1Char('-'));
        bool ok1 = false, ok2 = true;
        const int a = ends.value(0).trimmed().toInt(&ok1);
        const int b = ends.size() > 1 ? ends.value(1).trimmed().toInt(&ok2) : a;
        if (!ok1 || !ok2 || ends.size() > 2) continue;
        for (int n = std::min(a, b); n <= std::max(a, b); ++n)
            if (n >= 1 && n <= pageCount && !seen.contains(n - 1)) {
                seen.insert(n - 1);
                out << n - 1;
            }
    }
    return out;
}

namespace {
std::function<void(const QJsonObject &, const PrintReport &, const QPrinter *)> g_printObserver;
}

void setPrintObserver(const std::function<void(const QJsonObject &, const PrintReport &, const QPrinter *)> &observer) { g_printObserver = observer; }

void limitToSelection(PaintContext &ctx, const QStringList &ids)
{
    // (an object inside a group is the group's: the id of the group at the top of the page is the one that counts)
    QSet<QString> chosen;
    for (const QString &id : ids) {
        Document::Loc at = ctx.doc->find(id);
        for (int depth = 0; at.parent && depth < 64; ++depth) at = ctx.doc->find(at.parent->id);
        chosen.insert(at.item ? at.item->id : id);
    }
    ctx.opt.noMaster = true;
    ctx.around = [chosen](QPainter *painter, const Item &item, const std::function<void(QPainter *)> &draw) {
        if (chosen.contains(item.id)) draw(painter);
    };
}

int printDocument(Editor *ed, QPrinter *printer, const QJsonObject &opts, PrintReport *report)
{
    PrintReport own;
    if (!report && g_printObserver) report = &own;
    struct Told {
        const QJsonObject &opts;
        const PrintReport *report;
        const QPrinter *printer;
        ~Told()
        {
            if (g_printObserver && report) g_printObserver(opts, *report, printer);
        }
    } told{opts, report, printer};
    Document *d = ed->doc();
    // A catalog prints its merged pages: a record in each cell.
    std::unique_ptr<Document> catalogPages;
    if (opts.value("merged").toBool() && d->catalog.isActive() && !d->merge.isEmpty()) {
        catalogPages = mergeToNewPublication(*d);
        d = catalogPages.get();
    }
    const bool sheetLayout = d->setup.layout == PageSetup::MultiplePerSheet || d->setup.layout == PageSetup::Labels;
    const bool selection = opts.contains("selection");
    QString layout = opts.value("layout").toString(d->setup.layout == PageSetup::Booklet ? "booklet" : sheetLayout ? "multiple" : "one");
    // (a selection alone is of one page: a booklet would add the sheets of all the others, blank of it)
    if (selection && (layout == "booklet" || layout == "bookletTop")) layout = QStringLiteral("one");
    const PrinterMarks marks = PrinterMarks::fromJson(opts);
    const bool allowBleeds = opts.value("allowBleeds").toBool();
    const bool merged = opts.value("merged").toBool() && !d->merge.isEmpty();
    // Separations: one sheet per process plate, in plate order for each pass.
    QVector<int> plates{-1};
    if (opts.value("separations").toBool()) {
        plates.clear();
        const QString want = opts.value("plates").toString(QStringLiteral("CMYK"));
        for (int i = 0; i < 4; ++i)
            if (want.contains(QLatin1Char("CMYK"[i]))) plates << i;
        // Spot plates: "0"-"9" for the publication's spot colors.
        for (int i = 0; i < std::min<qsizetype>(10, d->print.spotColors.size()); ++i)
            if (d->print.usesSpots() && want.contains(QChar('0' + i))) plates << 4 + i;
        if (plates.isEmpty()) plates << 3;
    }
    int from = printer->fromPage() > 0 ? printer->fromPage() - 1 : 0;
    int to = printer->toPage() > 0 ? printer->toPage() - 1 : d->pages.size() - 1;
    if (printer->printRange() == QPrinter::CurrentPage) from = to = ed->currentPage();
    to = std::min(to, int(d->pages.size()) - 1);
    // The pages to print, in order: a list such as "1-3, 5", else the range.
    QVector<int> list = parsePageList(opts.value("pages").toString(), int(d->pages.size()));
    if (list.isEmpty())
        for (int i = from; i <= to; ++i) list << i;
    // Both sides by hand: a run of the physical sheets of the whole job, every record's sheets one after another (the first, third, ... or the others last first, with -1 for a
    // blank one). With several records a record of an odd number of sheets gets a blank back, so that the next record starts on a new sheet.
    const QString handRun = opts.value("handRun").toString();
    const bool booklet = layout == "booklet" || layout == "bookletTop";
    const QVector<QVector<int>> bookletSides = booklet ? bookletOrder(d->pages.size()) : QVector<QVector<int>>();
    QVector<int> records{catalogPages ? -1 : ed->mergeRecord()};
    if (merged) records = d->merge.includedRows();
    struct Send {
        int record, sheet, id;   // the record (an index in `records`), its sheet (-1: blank), and the sheet's number in the whole job (-1: blank)
    };
    // The last sheet first when asked for, and `copies` of the job sent, each set together (collated) or each sheet's copies together.
    const bool reverse = opts.value("reverse").toBool(), duplex = opts.value("duplex").toBool();
    const int copies = std::max(1, opts.value("copies").toInt(1));
    const bool collate = opts.value("collate").toBool(true);
    auto repeated = [&](const QVector<Send> &sends) {
        QVector<Send> out;
        if (collate) {
            for (int c = 0; c < copies; ++c) out += sends;
        } else {
            for (const Send &send : sends)
                for (int c = 0; c < copies; ++c) out.push_back(send);
        }
        return out;
    };
    auto sheetsToSend = [&](int count) {
        QVector<Send> out;
        const int each = handRun.isEmpty() || records.size() < 2 ? count : count + count % 2;
        if (report) report->all = int(records.size()) * each;
        if (handRun.isEmpty()) {
            for (int r = 0; r < records.size(); ++r)
                for (int i = 0; i < count; ++i) out.push_back({r, i, r * count + i});
            // (a front stays with its back where both sides of the paper are used, and each copy begins on a new sheet)
            return sheetSequence(out, Send{0, -1, -1}, reverse, duplex, copies, collate);
        }
        QVector<int> everything;
        for (int g = 0; g < records.size() * each; ++g) everything << g;
        const HandRuns<int> runs = handRuns(everything, -1);
        for (int g : handRun == "first" ? runs.first : runs.second) {
            if (g < 0 || g % each >= count) out.push_back({0, -1, -1});
            else out.push_back({g / each, g % each, g});
        }
        return repeated(out);
    };
    int sent = 0;
    QPainter p;
    if (tooManyToSend(qint64(std::max<qsizetype>(list.size(), booklet ? bookletSides.size() : 0)) * records.size() * plates.size(), copies)) {
        if (report) report->tooMany = true;
        return 0;
    }
    if (!p.begin(printer)) return 0;
    const QRectF sheet = printer->pageRect(QPrinter::Point);
    const double dev = printer->resolution() / 72.0;
    PaintContext ctx;
    ctx.doc = d;
    ctx.cache = &ed->cache();
    ctx.opt.output = true;
    ctx.opt.textOutput = TextOutput::Print;
    ctx.opt.grayscale = opts.value("grayscale").toBool();
    // The selection alone: only the objects named (or the groups that hold them) are drawn, in their places.
    if (selection) {
        QStringList ids;
        for (const QJsonValue &id : opts.value("selection").toArray()) ids << id.toString();
        limitToSelection(ctx, ids);
    }
    const QSizeF ps = d->pageSize();
    const QString title = ed->displayName();
    const QString stamp = QLocale().toString(QDateTime::currentDateTime(), QLocale::ShortFormat);
    int plate = -1;
    bool first = true;
    auto newSheet = [&](int index) {
        if (!first) printer->newPage();
        first = false;
        if (report) report->sheets << index;
        ++sent;
    };
    auto drawPage = [&](int page, const QRectF &target) {
        if (page < 0) return;
        if (report) report->pages << page;
        const double s = std::min(target.width() / ps.width(), target.height() / ps.height());
        const double bl = allowBleeds ? marks.bleedSize : 0;
        p.save();
        p.scale(dev, dev);
        p.translate(target.topLeft());
        p.scale(s, s);
        const QRectF area(QPointF(-bl, -bl), ps + QSizeF(2 * bl, 2 * bl));
        p.setClipRect(area);
        if (plate < 0) {
            Renderer::paintPage(&p, ctx, page);
        } else {
            // Plates print as halftone-ready grayscale at up to 300 dpi.
            const double res = std::min(300.0, printer->resolution() * 1.0) / 72.0 * s;
            QImage img(QSize(int(std::ceil(area.width() * res)), int(std::ceil(area.height() * res))), QImage::Format_RGB32);
            img.fill(Qt::white);
            QPainter ip(&img);
            ip.setRenderHint(QPainter::Antialiasing);
            ip.scale(res, res);
            ip.translate(bl, bl);
            renderPlateInto(&ip, ctx, page, plate);
            ip.end();
            p.drawImage(area, separationPlate(img, std::min(plate, 3)));
        }
        p.restore();
        if (marks.any()) {
            p.save();
            p.scale(dev, dev);
            PrinterMarks m = marks;
            m.bleedSize *= s;
            m.plate = plate;
            QString info = QCoreApplication::translate("Import", "%1  ·  Page %2 of %3  ·  %4").arg(title).arg(page + 1).arg(d->pages.size()).arg(stamp);
            if (plate >= 0) info += QStringLiteral("  ·  ") + plateName(plate, d);
            drawPrinterMarks(&p, QRectF(target.topLeft(), ps * s), m, info);
            p.restore();
        }
    };
    {
        if (booklet) {
            const bool top = layout == "bookletTop";
            for (const Send &send : sheetsToSend(int(bookletSides.size()))) {
                const int si = send.sheet;
                const QVector<int> side = si < 0 ? QVector<int>{-1, -1} : bookletSides[si];
                if (si >= 0) ctx.opt.mergeRecord = records[send.record];
                for (int pl : plates) {
                    plate = pl;
                    newSheet(send.id);
                    if (si < 0) continue;
                    if (!top) {
                        const double half = sheet.width() / 2;
                        const double s = std::min(half / ps.width(), sheet.height() / ps.height());
                        const QSizeF sz = ps * s;
                        drawPage(side[0], QRectF(QPointF(half - sz.width(), (sheet.height() - sz.height()) / 2), sz));
                        drawPage(side[1], QRectF(QPointF(half, (sheet.height() - sz.height()) / 2), sz));
                    } else {
                        // Top fold: the pages sit above and below a horizontal fold.
                        const double half = sheet.height() / 2;
                        const double s = std::min(sheet.width() / ps.width(), half / ps.height());
                        const QSizeF sz = ps * s;
                        drawPage(side[0], QRectF(QPointF((sheet.width() - sz.width()) / 2, half - sz.height()), sz));
                        drawPage(side[1], QRectF(QPointF((sheet.width() - sz.width()) / 2, half), sz));
                    }
                }
            }
        } else if (layout == "multiple") {
            // A publication laid out for several pages per sheet (business
            // cards, labels) places them by its own side and top margins and
            // gaps; any other is spaced evenly and centered.
            const bool ownSheet = d->setup.layout == PageSetup::MultiplePerSheet || d->setup.layout == PageSetup::Labels;
            const double gap = marks.any() ? 2 * kMarksMargin : 9;
            const double gapH = ownSheet ? d->setup.gapH : gap, gapV = ownSheet ? d->setup.gapV : gap;
            const double sideM = ownSheet ? d->setup.sideMargin : 0, topM = ownSheet ? d->setup.topMargin : 0;
            const int cols = std::max(1, int((sheet.width() - 2 * sideM + gapH + 0.001) / (ps.width() + gapH)));
            const int rows = std::max(1, int((sheet.height() - 2 * topM + gapV + 0.001) / (ps.height() + gapV)));
            const bool copies = opts.value("copiesPerSheet").toBool(true);
            const double ox = ownSheet ? sideM : (sheet.width() - (cols * ps.width() + (cols - 1) * gapH)) / 2;
            const double oy = ownSheet ? topM : (sheet.height() - (rows * ps.height() + (rows - 1) * gapV)) / 2;
            // (a sheet is one page, copied across it, or the next rows * cols pages)
            const int perSheetPages = copies ? 1 : rows * cols;
            const int sheetCount = int((list.size() + perSheetPages - 1) / perSheetPages);
            for (const Send &send : sheetsToSend(sheetCount)) {
                const int si = send.sheet;
                const int at = si * perSheetPages;
                if (si >= 0) ctx.opt.mergeRecord = records[send.record];
                for (int pl : plates) {
                    plate = pl;
                    newSheet(send.id);
                    if (si < 0) continue;
                    for (int rr = 0; rr < rows; ++rr)
                        for (int cc = 0; cc < cols; ++cc) {
                            const int k = copies ? at : at + rr * cols + cc;
                            if (k >= list.size()) continue;
                            drawPage(list[k], QRectF(QPointF(ox + cc * (ps.width() + gapH), oy + rr * (ps.height() + gapV)), ps));
                        }
                }
            }
        } else if (layout == "tiled" || ps.width() > sheet.width() * 1.05 || ps.height() > sheet.height() * 1.05) {
            // Poster and banner printing: tile across sheets with a small overlap.
            const double overlap = opts.value("overlap").toDouble(18);
            struct Tile {
                int page;
                double x, y;
            };
            QVector<Tile> tiles;
            for (int page : std::as_const(list))
                for (double y = 0; y < ps.height() - 0.5; y += sheet.height() - overlap)
                    for (double x = 0; x < ps.width() - 0.5; x += sheet.width() - overlap) tiles.push_back({page, x, y});
            for (const Send &send : sheetsToSend(int(tiles.size()))) {
                const int si = send.sheet;
                newSheet(send.id);
                if (si < 0) continue;
                ctx.opt.mergeRecord = records[send.record];
                const Tile &t = tiles[si];
                if (report) report->pages << t.page;
                p.save();
                p.scale(dev, dev);
                p.translate(-t.x, -t.y);
                p.setClipRect(QRectF(t.x, t.y, sheet.width(), sheet.height()));
                Renderer::paintPage(&p, ctx, t.page);
                p.restore();
            }
        } else {
            for (const Send &send : sheetsToSend(int(list.size()))) {
                const int si = send.sheet;
                if (si >= 0) ctx.opt.mergeRecord = records[send.record];
                for (int pl : plates) {
                    plate = pl;
                    newSheet(send.id);
                    if (si < 0) continue;
                    const QSizeF fit = ps.scaled(sheet.size(), Qt::KeepAspectRatio);
                    const QSizeF sz = (ps.width() <= sheet.width() && ps.height() <= sheet.height()) ? ps : fit;
                    drawPage(list[si], QRectF(QPointF((sheet.width() - sz.width()) / 2, (sheet.height() - sz.height()) / 2), sz));
                }
            }
        }
    }
    p.end();
    return sent;
}

bool printDocumentByHand(Editor *ed, QPrinter *printer, const QJsonObject &opts, QWidget *parent)
{
    QJsonObject run = opts;
    run["handRun"] = "first";
    PrintReport report;
    if (printDocument(ed, printer, run, &report) <= 0) return false;
    if (report.all < 2) return true;
    if (!askToTurnStack(parent)) return false;
    run["handRun"] = "second";
    return printDocument(ed, printer, run) > 0;
}

} // namespace jp
