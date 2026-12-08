// Pack and Go: the presentation with its fonts and the movies, sounds, and pictures it links to, in a ZIP or a folder (the part every app shares is libs/shell/app/packandgo).
#include "app/deckwindow.h"
#include "app/editor.h"
#include "app/notespane.h"
#include "app/packandgo.h"
#include "app/privacy.h"
#include "app/settings.h"
#include "io/presentationfile.h"
#include "office/officecrypt.h"

#include <QApplication>
#include <QFile>
#include <QTemporaryDir>

namespace jp {

PackReport DeckWindow::packAndGoTo(const QString &destination, PackMode mode, const PackAsk &ask, const PackLimits &limits)
{
    PackReport none;
    if (!m_ed->doc() || m_ed->doc()->pages.isEmpty()) {
        none.error = tr("There is no presentation to pack.");
        return none;
    }
    m_notes->commit();
    m_ed->endTextEdit();
    // (a presentation with a macro project is packed with it, as the macro-enabled kind it is saved as)
    const QString ending = deck::copyEnding(*m_ed->doc(), m_ed->filePath());
    BytesPackSource source(m_ed->displayName() + QLatin1Char('.') + ending, m_ed->filePath(), m_fileProtected ? (m_filePassword.isEmpty() ? office::defaultPassword() : m_filePassword) : QString(), [this, ending](QString *err, QStringList *notes) {
        QByteArray bytes;
        // A folder of its own, so that nothing is left in the shared temporary folder (the password is put on the copy by Pack and Go, after its links are moved).
        QTemporaryDir dir;
        if (!dir.isValid()) return bytes;
        const QString path = dir.filePath(QStringLiteral("presentation.") + ending);
        QStringList skipped, namesProblems;
        if (deck::saveAnyPresentationFile(*m_ed->doc(), path, err, &skipped, Settings::get().value(QStringLiteral("save/embedFonts"), true).toBool(), QString(), privacy::removeOnSave(),
                                          &namesProblems)) {
            QFile f(path);
            if (f.open(QIODevice::ReadOnly)) bytes = f.readAll();
        }
        if (!namesProblems.isEmpty()) notes->push_back(privacy::notTakenOutMessage(namesProblems));
        if (!skipped.isEmpty()) notes->push_back(tr("Left out of the presentation, as this kind of file can't hold it:\n%1").arg(skipped.join(QLatin1Char('\n'))));
        return bytes;
    });
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const PackReport report = jp::packAndGo(source, destination, mode, limits, ask);
    QApplication::restoreOverrideCursor();
    return report;
}

bool DeckWindow::packAndGo(bool toFolder)
{
    const QString destination = askPackAndGoDestination(this, m_ed->displayName() + QLatin1Char('.') + deck::copyEnding(*m_ed->doc(), m_ed->filePath()), toFolder);
    if (destination.isEmpty()) return false;
    return showPackAndGoReport(this, packAndGoTo(destination, toFolder ? PackMode::Folder : PackMode::Zip, packAndGoAsk(this)));
}

} // namespace jp
