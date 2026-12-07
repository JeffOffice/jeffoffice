# Info: properties, passwords, and Inspect
<!-- keywords: info, properties, title, author, subject, keywords, categories, comments, company, manager, custom properties, mark as final, final, read-only, password, encrypt, protect, inspect workbook, personal information, hidden sheets, hidden names, hidden objects, notes, external links, custom xml, show in folder, copy path, folder, path, version history, versions, go back -->

Click **File > Info** to see the facts about your workbook, and to protect it before you share it. Press **Esc** to go back to your workbook.

## Where the file is

At the top, the page shows where the file is saved. Click **Show in Folder** to open that folder. Click **Copy Path** to copy the path, so you can paste it into an email or a chat.

## Properties

Properties are facts about the workbook, such as its title and who wrote it. The page has a box for each one: **Title**, **Author**, **Subject**, **Keywords**, **Categories**, **Comments**, **Company**, and **Manager**. Type in a box and press **Tab** or **Enter**. JeffCrunch keeps the change, and writes it into the file the next time you save the workbook. The page also shows when the workbook was made, saved, and printed.

Click **Custom Properties** to make properties of your own, such as **Project** or **Client**. Click **Add**, type a name, choose what kind of value it is (text, a whole number, a number, yes or no, or a date), and type the value. JeffCrunch saves them as you typed them.

## Mark as Final

Click **Mark as Final** to tell readers the workbook is finished. JeffCrunch saves the workbook and then holds it for reading only. When someone opens it, the title bar says it is read-only. This is a gentle way to say "please don't change this". It is not a lock, because anyone can choose **Marked as Final** again to edit it.

## Always Open Read-Only

Click **Always Open Read-Only** to have the workbook open for reading only each time, so nobody changes it by accident. The choice is saved with the file when you save it. The next time someone opens the file, the status bar says it is open for reading only. To edit it, open **File > Info** and click **Always Opens Read-Only**. It is one click, so this is a reminder and not a lock. Other programs don't read this choice. A text file, an .xls file, and an .ods file can't hold it, so save the workbook as an .xlsx file first.

## Encrypt with Password

Click **Encrypt with Password** to ask for a password whenever the file is opened. This is the same as **Protect with Password**. See [Open password-protected workbooks](open-password). A password protects an **.xlsx** file with strong protection. A password **can't be found again** if you forget it. The versions you kept and the backup copy follow the password.

For stopping changes to a sheet or its layout, see [Protect a sheet or the workbook](protect).

## Protect the sheet or the sheets

**Protect Current Sheet** lets you choose what people may change on the sheet you are on, with a password if you like. **Protect Workbook Structure** stops people from adding, deleting, moving, hiding, or renaming sheets. Both are also on the **Review** tab.

## Version History

**Version History** keeps copies of your workbook on this computer. Nothing is sent anywhere. A copy is called a version. Keep one before a big change.

- **Keep a Version** saves the workbook as it is now, with a name you choose.
- **Open a Copy** opens a version in a window of its own, so you can look at it beside the workbook.
- **Go Back to It** puts a version back as your workbook. The workbook as it is now is kept as a version first, so nothing is lost.
- **Delete** throws a version away.

The workbook must be saved first, because versions belong to a file. Going back works for an .xlsx file.

## Inspect Workbook

Click **Inspect Workbook** before you send a workbook to someone. It lists what the file holds that you may not want to share, and how many of each it found:

- **Notes** are notes that people left on cells. **Remove All** takes them off.
- **Document properties and personal information** are the author, the person who last saved it, the company, and the manager. **Remove All** clears them.
- **Hidden sheets** are sheets that do not show as tabs. **Show All** shows them, so you can see what they hold, and delete the ones you don't want.
- **Hidden rows and columns** are lines you hid by hand. Rows hidden by a filter are not counted here. **Show All** shows the rest, so you can see what they hold.
- **Rows hidden by a filter** are the rows a filter on a sheet or in a table hides. **Show All** takes the conditions off those filters, so every row shows. The filter and its buttons stay, and one Undo hides the rows again on every sheet. A sheet that is protected can't be changed: the line says which sheet, and its rows stay hidden until you unprotect it.
- **Hidden names** are names that are set to be hidden, so lists of names do not offer them. **Show All** shows them all in one step, which you can undo, so you can see what they stand for. They stay in the workbook, because a formula may read one.
- **Hidden objects** are charts, pictures, shapes, and text boxes that are set to be hidden, so they do not show or print. **Remove All** takes them out of the file when you save, with the pictures and chart data only they used. This can't be undone. That includes a hidden shape inside a group that shows. If a line under the count says some drawings are too big to check all the way through, or that shapes of an older kind can't be read, the count is not complete, and the row says "Not fully checked" instead of "None found".
- **Headers and footers** are the text printed at the top and the bottom of every page. **Remove All** clears them on every sheet.
- **External links** are links to values in other workbooks. **Remove All** turns each cell that reads one into the number or text it shows now, and leaves out the links when you save. A name that stood for a place in another workbook becomes **#REF!**, which is an error that says the place is gone. You can't undo this, so save a copy first if you may want the links back.
- **Custom XML data** is data that other programs added to the file, which you can't see on a sheet. **Remove All** leaves it out when you save.

Save the workbook afterward to keep the clean copy.

**Remove personal information from this file when saving**, under the cards, does it every time you save, for any file, without changing the document you have open. It is the same box as in **Options**, and the same in every JeffOffice app.

## Check Compatibility for .csv

Pick **.csv** in **Check Compatibility** to see what a .csv file would leave out of your workbook. A .csv file holds only the values of one sheet. The list names the other sheets, the formulas (the file has their results), the pictures, charts, notes, pivot tables, and the rest that your workbook has, the defined names and tables, and always everything that is not a value, such as number formats, fonts, colours, borders, column widths, merged cells, frozen panes, filters, conditional formatting, data validation, links, and print settings. It also lists the choices kept in the file's properties, such as Mark as Final and Always Open Read-Only. It saves nothing. Choose **Save as .xlsx** when you save to keep them all.

## Check Compatibility

Click **Check Compatibility**, then pick **.xls**, **.ods**, or **.csv** to see what that kind of file would not hold. It lists the parts of the workbook that would be left out or cut to fit, such as charts, notes, or rows past the old limit, and the choices kept in the file itself, Mark as Final and Always Open Read-Only, when they are on. It also names the newer functions your formulas use (in cells, names, conditional formats, validation rules, table columns, and charts), because a program older than the function can't work it out, and the slicers and timelines that an .ods file does not hold. It saves nothing, and your workbook stays as it is.
