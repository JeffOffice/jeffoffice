# Screen readers, high contrast, and alt text
<!-- keywords: accessibility, screen reader, narrator, blind, low vision, high contrast, dark mode, dark theme, focus outline, alt text, alternative text, picture description, zoom, magnify, keyboard only -->

JeffPub is built so that people who use screen readers, the keyboard, or high-contrast colours can use it too.

## Screen readers

A **screen reader** is a program that reads the screen aloud. JeffPub works with screen readers such as Narrator on Windows. Every control has a name and a description. This includes the ribbon's tabs, buttons, galleries, and colour buttons, the Pages list, the page, the task panes, and the status bar.

In every dialog, each box, list, and button has a name too: a box with a label beside it or above it is named by that label, and a button with only a picture is named by its tip. JeffWrite, JeffCrunch, and JeffDeck name their controls the same way. A drop-down list that only shows a symbol, such as a comparison sign, is read by its symbol.

The objects on the page are read too. On the page, press **Tab** to select the next object: the screen reader says what kind it is and what it holds, such as "Text box: Spring sale" or "Picture: a red barn", then where it is and how big. A picture without alt text is read as "Picture, no alt text", so you know which ones still need it. Press **Enter** to type in a text box; the screen reader can then read its text, the line or word the cursor is on, and what you select.

- The Pages list reads each page as "Page 1", "Page 2", and so on. If you gave a page a name, the name follows, as in "Page 3, Cover".
- The page area is called "Page". Its description tells you the keys to use: Tab selects the next object, the arrow keys move it, Enter edits its text, and Delete removes it.
- Tabs are read as ribbon tabs. Tabs that appear when you select something also name their group, such as Picture Tools.

## Use the keyboard

You can reach the ribbon, the Pages list, and the objects on the page with the keyboard alone. Press F6 to move between the ribbon, the Pages list, and the page. Press Alt to see KeyTips. A coloured outline shows which control has the focus. See [Use JeffPub with the keyboard](keyboard).

## Change the colours

- **Dark or light**: click **File > Options**, and on the **General** tab, set **Theme** to **Light**, **Dark**, or **Use system setting**. The change happens at once.
- **High contrast**: on Windows, when you turn on a high-contrast theme, JeffPub follows it. It uses the colours Windows chose, and it changes as you turn the theme on or off.

## Make pictures easier to understand

**Alt text** (alternative text) is a short description of a picture or other object. Screen readers read it aloud. JeffPub also puts it in web pages and e-books you save.

1. Right-click the picture or object.
2. Click **Format Object…**.
3. Click the **Alt Text** tab.
4. Type a description in the **Alternative text** box.
5. Click **OK**.

Say what the picture shows, in a few words, such as "Two children planting a tree". Icons and barcodes you insert get alt text by themselves.

## Check the page

Click **Review > Check Accessibility** to list what may be hard for some people to use. Besides pictures and shapes with no alt text, it finds five more things.

- **Text that is hard to read.** Text needs enough *contrast* with what is behind it: the fill of its box, or the page colour where the box has none. The checker works out the contrast as a ratio. A ratio of 4.5 to 1 is enough for ordinary text, and 3 to 1 is enough for large text (18 points or more, or 14 points or more in bold). For example, grey #777777 on white is 4.48 to 1, just short, and #767676 is 4.54 to 1. Choose a darker text colour or a lighter background. Where text is over a picture, the checker can't tell, so it adds a tip to check the contrast by eye.
- **Objects read in a different order.** A screen reader and a tagged PDF read a page's objects from the back of the stack to the front. If that order is not top to bottom, then left to right, the checker lists the objects that are out of place as tips. Click **Reading Order** to see the objects in the order they are read. Select one and click **Read Earlier** or **Read Later**, or drag it. Each move is one step of Undo, and it also changes which object is in front.
- **A table with no header row.** A screen reader uses the first row of a table to name its columns. A table whose first row is not marked as a header row is listed as a warning. Click the problem, then click **Use the first row as a header** to turn the header row on. It is one step of Undo.
- **A table with merged cells.** A screen reader can lose its place in a table when cells are merged, so a table with a merged cell is listed as a warning. Keep each cell of a table whole: split the merged cells, or use two tables.
- **A link that does not say where it goes.** A screen reader can read out the links of a page as a list, so each link's words should name the page it opens. A link whose words are its own address, are only "here", "click here", "read more", or a word like them, or are empty, is listed as a warning. Change the words, as in "Our annual report" instead of "click here". The first 50 are listed one by one, and the rest are counted in one line.

## Make the page bigger

Zoom in to read small text. Use the **Zoom** controls in the status bar, hold Ctrl and turn the mouse wheel, or pick a size in the **Zoom** box on the **View** tab. The zoom slider goes from about 10% to 1600%.

## Related

- [Use JeffPub with the keyboard](keyboard)
- [Add and adjust pictures](pictures)
- [Change JeffPub's settings](options)
- [Save as a picture, web page, or e-book](export)
