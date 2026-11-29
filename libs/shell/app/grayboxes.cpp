#include "app/grayboxes.h"

#include "app/plaintext.h"

#include <QCoreApplication>
#include <QMessageBox>
#include <QPushButton>
#include <QString>

namespace jp {

namespace {

std::function<bool(int, GrayBoxJob)> &standIn()
{
    static std::function<bool(int, GrayBoxJob)> f;
    return f;
}

int g_asked = 0;

} // namespace

void setGrayBoxStandIn(const std::function<bool(int, GrayBoxJob)> &f) { standIn() = f; }

int grayBoxQuestionsAsked() { return g_asked; }

QString grayBoxQuestion(int count, GrayBoxJob job)
{
    if (job == GrayBoxJob::Print)
        return QCoreApplication::translate("jp::GrayBoxes", "%n picture is too complex to draw, so it will print as a gray box.", nullptr, count);
    return QCoreApplication::translate("jp::GrayBoxes", "%n picture is too complex to draw, so it will be exported as a gray box.", nullptr, count);
}

bool askGrayBoxes(QWidget *parent, int count, GrayBoxJob job)
{
    if (count <= 0) return true;
    ++g_asked;
    if (standIn()) return standIn()(count, job);
    const bool print = job == GrayBoxJob::Print;
    jp::MessageBox box(QMessageBox::Warning, print ? QCoreApplication::translate("jp::GrayBoxes", "Print") : QCoreApplication::translate("jp::GrayBoxes", "Export"), grayBoxQuestion(count, job),
                    QMessageBox::NoButton, parent);
    box.setObjectName(QStringLiteral("grayBoxes"));
    box.setTextFormat(Qt::PlainText);
    QPushButton *anyway = box.addButton(print ? QCoreApplication::translate("jp::GrayBoxes", "Print Anyway") : QCoreApplication::translate("jp::GrayBoxes", "Export Anyway"), QMessageBox::AcceptRole);
    QPushButton *cancel = box.addButton(QMessageBox::Cancel);
    box.setDefaultButton(cancel);
    box.setEscapeButton(cancel);
    box.exec();
    return box.clickedButton() == anyway;
}

} // namespace jp
