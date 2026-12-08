// Make an Email: the workbook, or the workbook as a PDF, in a message file for an email program. The message is written by libs/shell/app/emailops.cpp.

#include "app/settings.h"
#include "app/crunchwindow.h"
#include "app/pdfprotection.h"

#include "app/emailops.h"
#include "app/filedialogs.h"
#include "app/plaintext.h"
#include "core/appinfo.h"
#include "core/printjob.h"
#include "core/sheetobjects.h"
#include "io/crypto.h"
#include "app/privacy.h"
#include "office/officecrypt.h"
#include "office/privacy.h"
#include "sheet/xlsxsave.h"
#include "app/otherformats.h"
#include "office/macroparts.h"

#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileInfo>
#include <QLabel>
#include <QSaveFile>
#include <QScopeGuard>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QVBoxLayout>

namespace jp {

bool CrunchWindow::exportEmail(EmailWhat what, const PdfProtection &protect)
{
    if (!m_session || !m_loaded || !m_loaded->book || m_saving || !commitEdit()) return false;
    if (m_loading || !m_haveCalc) {
        notice(tr("Email"), tr("The workbook is still being read. Make the message when the status bar says Ready."), true);
        return false;
    }
    // (the message holds what the formulas are worth, so it is not made while they are being worked out)
    if (m_calculating) {
        notice(tr("Email"), tr("The formulas are still being worked out. Make the message when the status bar says Ready."), true);
        return false;
    }
    const QString name = m_path.isEmpty() ? displayName() : QFileInfo(m_path).completeBaseName();
    QString err;
    QByteArray bytes;
    bool declined = false;
    QStringList namesProblems;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    if (what == EmailWhat::Workbook) {
        syncPanes();
        crunch::EditSession::Snapshot snapshot;
        if (m_session->takeSnapshot(&snapshot, &err, false)) {
            if (m_objects) m_objects->addToSave(&snapshot.changes);
            // (a workbook of the older binary form with a macro project is sent as the kind that holds it)
            if (!copyTargetKind().isEmpty()) snapshot.changes.targetKind = copyTargetKind();
            office::sheet::SaveReport report;
            if (office::sheet::saveXlsx(*m_loaded->book, snapshot.changes, &bytes, &err, &report)) {
                // (Options > Privacy: the names stay out of a file that is sent away)
                if (privacy::removeOnSave()) bytes = office::removePersonalFromPackage(bytes, nullptr, &namesProblems);
                // (a workbook with a password stays locked with it; the password is never in the message)
                if (m_fileProtected) bytes = office::encryptPackage(bytes, m_filePassword.isEmpty() ? office::defaultPassword() : m_filePassword);
            } else {
                bytes.clear();
            }
        }
    } else {
        QTemporaryDir dir;
        crunch::PrintJobOptions options = m_printChoices->job;
        options.what = crunch::PrintWhat::Workbook;
        options.pdfTags = Settings::get().value(QStringLiteral("export/pdfTags"), true).toBool();   // (tagged for screen readers, as an export is)
        const QString path = dir.filePath(QStringLiteral("workbook.pdf"));
        if (dir.isValid() && exportPdfTo(path, options, QString(), &err, &declined, &protect)) {
            QFile f(path);
            if (f.open(QIODevice::ReadOnly)) bytes = f.readAll();
        }
    }
    QApplication::restoreOverrideCursor();
    if (!namesProblems.isEmpty()) notice(tr("Email"), privacy::notTakenOutMessage(namesProblems), true);
    if (bytes.isEmpty() && declined) return false;
    if (bytes.isEmpty()) {
        jp::plainWarning(this, tr("Email"), tr("%1 couldn't make the message.\n%2").arg(appInfo().name, err));
        return false;
    }
    QVector<write::EmailPart> attachments;
    QString text;
    if (what == EmailWhat::Workbook) {
        const QString kind = copyKind();
        // (a workbook with a macro project is sent with it, as the macro-enabled kind it is saved as)
        attachments.push_back(crunch::workbookKindHoldsMacros(kind)
                                  ? write::EmailPart{name + QLatin1Char('.') + kind, kind == QLatin1String("xlam") ? QStringLiteral("application/vnd.ms-excel.addin.macroEnabled.12") : office::macroMediaType(office::MacroProgram::Workbook, kind == QLatin1String("xltm") ? office::MacroKind::Template : office::MacroKind::Plain), bytes, QString()}
                                  : write::EmailPart{name + QStringLiteral(".xlsx"), QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet"), bytes, QString()});
        text = tr("The workbook \"%1\" is attached.").arg(name);
    } else {
        attachments.push_back({name + QStringLiteral(".pdf"), QStringLiteral("application/pdf"), bytes, QString()});
        text = tr("The workbook \"%1\" is attached as a PDF.").arg(name);
    }
    const office::PackageProps props = properties();
    const QString subject = props.title.isEmpty() ? name : props.title;
    const QString dir = m_path.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) : QFileInfo(m_path).absolutePath();
    const QString filter = tr("Email Message (*.eml)");
    const QString suggested = dir + QLatin1Char('/') + name + QStringLiteral(".eml");
    QString path = askForSavePath(tr("Save Email"), suggested, filter);
    if (path.isEmpty()) return false;
    if (QFileInfo(path).suffix().compare(QLatin1String("eml"), Qt::CaseInsensitive) != 0) path += QStringLiteral(".eml");
    const QByteArray message = write::emailMessage(subject, text, attachments);
    QSaveFile file(path);
    if (!(file.open(QIODevice::WriteOnly) && file.write(message) == message.size() && file.commit())) {
        err = file.errorString();
        jp::plainWarning(this, tr("Email"), tr("%1 couldn't save \"%2\".\n%3%4").arg(appInfo().name, QFileInfo(path).fileName(), err, saveFailureHint(err)));
        return false;
    }
    statusBar()->showMessage(tr("Saved %1. Open it in your email program, add who it is for, and send it.").arg(QFileInfo(path).fileName()), 8000);
    return true;
}

QString CrunchWindow::emailMacrosNote() const
{
    if (!m_loaded || !m_loaded->book || !crunch::workbookKindHoldsMacros(copyKind())) return QString();
    const QString name = m_path.isEmpty() ? displayName() : QFileInfo(m_path).completeBaseName();
    return tr("The workbook keeps its macros. It is attached as \"%1\".").arg(name + QLatin1Char('.') + copyKind());
}

bool CrunchWindow::exportEmailAsk(const PdfProtection &fromPage)
{
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("emailDialog"));
    dialog.setWindowTitle(tr("Make an Email"));
    auto *layout = new QVBoxLayout(&dialog);
    auto *intro = new QLabel(tr("This makes a message file. Nothing is sent. Open the file in your email program, add who it is for, and send it."), &dialog);
    intro->setWordWrap(true);
    intro->setTextFormat(Qt::PlainText);
    layout->addWidget(intro);
    auto *what = new QComboBox(&dialog);
    what->setObjectName(QStringLiteral("emailWhat"));
    what->setAccessibleName(tr("What the message holds"));
    what->addItem(tr("The workbook, as a file"), int(EmailWhat::Workbook));
    what->addItem(tr("The workbook, as a PDF"), int(EmailWhat::Pdf));
    layout->addWidget(what);
    // A password for a PDF (the workbook as a file keeps the password of its own; see exportEmail). It starts as the Export page's, if one was set there.
    auto *protect = new PdfProtectionRow(&dialog);
    protect->setProtection(fromPage);
    // (a file that keeps macros says so before the message is saved: what the attachment is named, and that it holds them)
    auto *macrosNote = new QLabel(emailMacrosNote(), &dialog);
    macrosNote->setObjectName(QStringLiteral("emailMacrosNote"));
    macrosNote->setWordWrap(true);
    macrosNote->setTextFormat(Qt::PlainText);
    layout->addWidget(macrosNote);
    layout->addWidget(protect);
    auto syncProtect = [what, protect, macrosNote] {
        protect->setEnabled(what->currentData().toInt() == int(EmailWhat::Pdf));
        macrosNote->setVisible(what->currentData().toInt() == int(EmailWhat::Workbook) && !macrosNote->text().isEmpty());
    };
    connect(what, &QComboBox::currentIndexChanged, &dialog, syncProtect);
    syncProtect();
    auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);
    if (dialog.exec() != QDialog::Accepted) return false;
    const EmailWhat chosen = static_cast<EmailWhat>(what->currentData().toInt());
    PdfProtection locked = chosen == EmailWhat::Pdf ? protect->protection() : PdfProtection();
    const auto wipe = qScopeGuard([&locked] { locked.wipe(); });
    return exportEmail(chosen, locked);
}

} // namespace jp
