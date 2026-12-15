# Set up the pages
<!-- keywords: theme, themes, theme colors, theme fonts, colors, fonts, accent, heading font, body font, background, picture behind cells, tile, wallpaper, page layout, margins, orientation, portrait, landscape, paper, size, print area, page break, breaks, print titles, titles, repeat rows, scale to fit, fit to page, gridlines, headings, sheet options, right to left, mirror, theme colours, colours -->

The **Page Layout** tab decides how a sheet is cut into pages when it is printed or made into a PDF. Each sheet keeps its own choices, and they are saved in the workbook. Every change is one step you can undo.

## Themes, colours, and fonts

A workbook has a **theme**: twelve colours and two fonts (one for headings and one for body text) that its cells, cell styles, table styles, shapes, and charts can name instead of copying. When you change the theme, everything that names it changes with it: a cell filled with "Accent 1, lighter 40%" turns to the new Accent 1, lighter by the same amount.

- **Themes** lists ready-made themes that set colours and fonts together. **Browse for Themes** takes the theme from a theme file, a workbook, a document, or a presentation. **Save Current Theme** keeps this workbook's theme in a file, and **Reset to the Workbook's Theme** gives back the theme the workbook had when you opened it.
- **Colours** changes only the twelve colours. **Create New Theme Colours** lets you set your own and name them; every JeffOffice app then lists them.
- **Fonts** changes only the heading and body fonts. Cells that use the theme's fonts follow; cells set in a font by name keep it.

Each choice is one step you can undo. The colour buttons (Fill Colour, Font Colour, Borders, and Tab Colour) show the theme's colours in a row with lighter and darker versions under each; a colour you pick from there stays a theme colour, so it changes with the theme. A colour from **Standard Colours** or **More Colours** stays as you picked it.

A new workbook starts with JeffOffice's own theme. A shape or chart you make here keeps the colours it was given; one that came in the file and names a theme colour follows the theme. A workbook opened from an older binary file or an OpenDocument file has no theme to change, so these buttons offer nothing for it. When you save a workbook as an OpenDocument file, which has no themes, the colours are written as they look.

## Margins, orientation, and size

- **Margins** sets the blank space around the cells. **Standard**, **Wide**, and **Narrow** are ready-made sets. **Custom Margins** opens the Page Setup dialog, where you can type each one, and say how far the header and footer sit from the edge of the paper.
- **Orientation** is **Portrait** (the paper is taller than wide) or **Landscape** (wider than tall).
- **Size** is the paper: Letter, Legal, A4, and others. **More Paper Sizes** lists them all.
  If your computer has a printer, the **Size** menu and the **Paper** list in Page Setup also have the paper sizes that printer offers and the standard list does not, each with its size, below the standard ones. Choosing one sets the page to that size, kept to a quarter of a point. The size is saved in the file like any custom size, so the file opens the same on a computer with no printer. Sizes larger than the largest page this app makes are not listed.

## Print area

By default a sheet prints everything that has something in it: values, formulas, and cells with a visible border or fill, and any chart, picture, or shape. To print only part:

1. Select the cells you want.
2. Choose **Print Area > Set Print Area**.

**Add Selection to Print Area** puts a second block of cells in the print area. Each block prints on pages of its own. **Clear Print Area** goes back to printing everything. Rows or columns you insert or delete inside the print area change it along with the cells.

## Page breaks

Where one page ends and the next begins is worked out from the paper, the margins, and the sizes of your rows and columns: a row or column is never cut in half. To end a page earlier, select the cell below and to the right of where the break should go, and choose **Breaks > Insert Page Break**. With a whole row selected the break goes above it, and with a whole column selected it goes to its left. **Remove Page Break** takes away the break above or to the left of the selected cell, and **Reset All Page Breaks** takes away every break you set. Page breaks you set are ignored while a sheet is being shrunk to fit.

## The Page Breaks view

**View > Page Breaks** (or the button at the bottom right of the window) shows the sheet cut into the pages it prints on. The cells that print stay as they are, everything else is shaded, and each page has its number over its cells. A dashed line is a break JeffCrunch worked out, and a solid line is one you set.

- **Move a break.** Drag a line to another row or column. It becomes a break you set there, and the pages after it are cut again.
- **Remove a break.** Drag a line off the printed cells, onto the row numbers or column letters.
- **Change the print area.** Drag the blue edge of the printed cells. If you have not set a print area, the cells that print on their own become one, with that edge moved.

Each drag is one step of Undo. While a sheet is being shrunk to fit, its breaks are ignored, so the lines cannot be dragged. **Normal** brings back the cells as they were. The view each sheet was left in is saved with the workbook.

## The Page Layout view

**View > Page Layout** (or the middle button at the bottom right of the window) shows the sheet as the pages it prints on, one below the other, each as a sheet of paper with its margins and a gap between pages. Rulers run along the top and down the left. The header and footer are drawn where they print, and so are pictures in them.

- **Work in the cells.** Click a cell to choose it, drag to choose several, and use the arrow keys, typing, F2, and a double click as you do in the Normal view. What you type goes in a strip over the cell on its page.
- **Start from the Insert tab.** **Insert > Header and Footer** shows the pages (when they are not shown) and opens the middle of the first page's header, ready to type. Click another part of the header or footer to type there instead.
- **Type a header or footer.** Move the pointer over the top or bottom margin of a page: its left, middle, and right parts light up. Click one and type. The **Header and Footer** tab appears, with buttons that put in the page number, the number of pages, the date, the time, the file's folder and name, the sheet's name, and a picture; its choices give the first page, and the odd and even pages, headers and footers of their own, and say whether the header grows with the cells and lines up with the margins. **Header** and **Footer** on that tab are galleries of ready forms, such as **Page 1**, **Page 1 of ?**, the sheet's name, the file's name, and the date. Choosing one replaces the whole header or footer of the pages you are typing in (words you were still typing in it are not kept). **(none)** empties it. **Go to Header** and **Go to Footer** open the middle part of that margin to type in. Press **Ctrl+Enter**, or click anywhere else, to finish; **Esc** gives it up. Each finished header or footer is one step of Undo.
- **Zoom** with the slider, or hold **Ctrl** and turn the mouse wheel.

Only the pages in view are drawn, so a sheet of thousands of pages opens at once. The view each sheet was left in is saved with the workbook.

## Print titles

**Print Titles** repeats rows at the top, and columns at the left, of every page after the one they are on, so that a heading row is on every page. Type the rows (such as **1:3**) and the columns (such as **A:B**) on the Sheet tab of the Page Setup dialog.

## Scale to fit

**Width** and **Height** shrink the cells until the sheet is no wider, or no taller, than that many pages. **Automatic** lets that direction take as many pages as it needs. **Scale** prints at a percent of full size, from 10 to 400, and works while Width and Height are both **Automatic**. If shrinking to fit would make the letters very small, the Print screen says so.

## Sheet options

**Show Gridlines** and **Show Headings** change the screen only. **Print Gridlines** puts the lines between cells on paper, and **Print Headings** puts the row numbers and column letters on paper.

**Sheet Right-to-Left** makes the sheet read from the right. Column A moves to the right edge, and the columns count toward the left. The row numbers move to the right edge too. Use it for languages that are written from right to left, such as Arabic and Hebrew. It changes how the sheet looks on the screen, and the choice is saved with the sheet, so it comes back when you open the workbook. It is not a step you can undo: click it again to turn it off.

## Background

**Background** (in the **Page Setup** group) puts a picture behind the cells of the sheet. Choose a PNG, JPEG, GIF, or BMP picture. The picture is repeated like tiles to fill the sheet, and it moves with the cells when you scroll. A cell that has a fill colour hides the picture, so give the cells you want to read easily a fill. The picture shows on the screen only: it is not printed, and it does not go into a PDF.

**Delete Background** takes the picture away. Both are steps you can undo. The picture is saved with the sheet and comes back when you open the workbook. In an .ods copy it is saved as the page's background picture, which other programs may print. A picture file larger than 8 MB, or with too many dots, is refused, and so is a picture that would make all the pictures of the workbook (backgrounds, headers, and footers) larger than 64 MB together. A picture of more than 2,400 dots on a side is still tiled at its real size.

## More choices

The small arrow at the corner of the **Page Setup** group opens the Page Setup dialog, which has all of these and more: [The Page Setup dialog](page-setup).
