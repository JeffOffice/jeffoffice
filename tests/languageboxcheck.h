#pragma once
// For the window tests of the apps that share the language box (libs/shell/app/translate.cpp): what its list must offer, whatever the machine's own language.
#include "text/dictionaries.h"

#include <QDialog>
#include <QLineEdit>
#include <QListWidget>
#include <QRegularExpression>
#include <QSet>
#include <QtTest>

// The row of the box's list that has `tag`, or -1.
inline int languageRow(QListWidget *list, const QString &tag)
{
    for (int i = 0; i < list->count(); ++i)
        if (list->item(i)->data(Qt::UserRole).toString() == tag) return i;
    return -1;
}

// The name a row is sorted by (its text without the mark of a language that is checked), folded as the list folds it: letters without their accents, in lower case.
inline QString languageSortKey(QListWidgetItem *item)
{
    QString key;
    for (const QChar c : item->data(Qt::UserRole + 1).toString().normalized(QString::NormalizationForm_D))
        if (c.category() != QChar::Mark_NonSpacing) key += c.toCaseFolded();
    return key;
}

// The box lists every language a file can hold (more than the dictionaries'), each tag once and written as a language and a region; it is in the order of the names; the languages the
// program checks are marked and the others are not; and the filter box narrows the list to the names that have what is typed.
inline void checkLanguageBox(QDialog *d)
{
    auto *list = d->findChild<QListWidget *>(QStringLiteral("languages"));
    QVERIFY(list);
    QVERIFY2(list->count() > 200, qPrintable(QString::number(list->count())));
    static const QRegularExpression tagForm(QStringLiteral("^[a-z]{2,3}(-[A-Z]{2})?$"));
    QSet<QString> tags;
    for (int i = 0; i < list->count(); ++i) {
        const QString tag = list->item(i)->data(Qt::UserRole).toString();
        QVERIFY2(tagForm.match(tag).hasMatch(), qPrintable(tag));
        QVERIFY2(!tags.contains(tag), qPrintable(tag));
        tags.insert(tag);
        if (i > 0) QVERIFY2(languageSortKey(list->item(i - 1)) <= languageSortKey(list->item(i)), qPrintable(list->item(i - 1)->text() + QStringLiteral(" / ") + list->item(i)->text()));
        // (marked: the text is the name and a word more; else the name alone)
        const QString name = list->item(i)->data(Qt::UserRole + 1).toString();
        QVERIFY2(!name.isEmpty(), qPrintable(tag));
        if (jp::dict::match(tag).isEmpty()) QCOMPARE(list->item(i)->text(), name);
        else QVERIFY2(list->item(i)->text().startsWith(name) && list->item(i)->text().size() > name.size(), qPrintable(list->item(i)->text()));
    }
    for (const jp::dict::Language &l : jp::dict::languages()) QVERIFY2(tags.contains(l.code), qPrintable(l.code));
    for (const char *tag : {"hu-HU", "pl-PL", "cs-CZ", "el-GR", "tr-TR", "sv-SE", "ja-JP", "fr-CA"}) QVERIFY2(tags.contains(QLatin1String(tag)), tag);
    QVERIFY(languageRow(list, QStringLiteral("en-US")) < languageRow(list, QStringLiteral("fr-FR")));
    QVERIFY(languageRow(list, QStringLiteral("fr-FR")) < languageRow(list, QStringLiteral("hu-HU")));
    QVERIFY(languageRow(list, QStringLiteral("es-VE")) < languageRow(list, QStringLiteral("uk-UA")));
    QVERIFY(languageRow(list, QStringLiteral("uk-UA")) < list->count() - 1);   // (not last: languages after it by name are listed)
    QCOMPARE(list->item(languageRow(list, QStringLiteral("hu-HU")))->text(), jp::dict::languageName(QStringLiteral("hu-HU")));
    QVERIFY(jp::dict::languageName(QStringLiteral("hu-HU")) != QLatin1String("hu-HU"));   // (a name a person reads, not the tag)
    // the filter box
    auto *filter = d->findChild<QLineEdit *>(QStringLiteral("languageFilter"));
    QVERIFY(filter);
    const QString part = jp::dict::languageName(QStringLiteral("hu-HU")).left(4).toUpper();
    filter->setText(part);
    int shown = 0;
    for (int i = 0; i < list->count(); ++i)
        if (!list->item(i)->isHidden()) {
            ++shown;
            QVERIFY2(list->item(i)->text().contains(part, Qt::CaseInsensitive), qPrintable(list->item(i)->text()));
        }
    QVERIFY(shown >= 1 && shown < list->count());
    QVERIFY(!list->item(languageRow(list, QStringLiteral("hu-HU")))->isHidden());
    QVERIFY(list->currentItem() && !list->currentItem()->isHidden());   // (the chosen row is one that shows)
    // the search looks at the names, not at the words that say a language is checked
    filter->setText(QStringLiteral("checked for spelling"));
    for (int i = 0; i < list->count(); ++i) QVERIFY2(list->item(i)->isHidden(), qPrintable(list->item(i)->text()));
    filter->clear();
    for (int i = 0; i < list->count(); ++i) QVERIFY(!list->item(i)->isHidden());
}

// Chooses `tag` in the box's list (clearing the filter first).
inline void chooseInLanguageBox(QDialog *d, const QString &tag)
{
    auto *list = d->findChild<QListWidget *>(QStringLiteral("languages"));
    QVERIFY(list);
    if (auto *filter = d->findChild<QLineEdit *>(QStringLiteral("languageFilter"))) filter->clear();
    const int row = languageRow(list, tag);
    QVERIFY2(row >= 0, qPrintable(tag));
    list->setCurrentRow(row);
    QCOMPARE(list->currentItem()->data(Qt::UserRole).toString(), tag);
}
