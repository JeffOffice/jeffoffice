# Charts, sparklines, pictures, and shapes
<!-- keywords: embedded object, insert object, object from a range, object from a chart, object from a page, paste as object, objects list, edit object, field buttons, pivot chart buttons, group, ungroup, align, align left, distribute, select objects, several shapes, pick several, drag box, chart filters, hide series, recommended charts, chart suggestions, chart, graph, column, bar, line, pie, area, scatter, combo, radar, filled radar, spider chart, legend, title, gridlines, data labels, chart data, chart kind, looks, layouts, move, resize, picture, shape, object, series, trendline, trend line, equation, R-squared, second axis, sparkline, sparklines, date axis, win/loss, tiny chart, markers, name, alt text, alternative text, logarithmic, log scale, save as picture, template, crtx, title text, legend key, selection pane, shape fill, shape outline, rotate, flip, crop, edit text, picture border, insert picture, icons, icon, wmf, emf, shape styles, styles, insert shape, text box, shapes, arrow, oval, rectangle, star, diagram, diagrams, online pictures, free pictures, openverse, wikimedia commons, license, credit, text art, wordart, warp, compress pictures, make pictures smaller, file size, ppi, delete cropped areas, barcode, QR code, link a shape to a cell, shape shows a cell, text box shows a cell, cell value in a shape, licence -->

A chart is a picture of numbers that stays tied to them: change a number and the chart changes with it. Pictures and shapes sit over the cells the same way, but they are not tied to any numbers.

## Make a chart

1. Select the numbers you want to chart. If the first row has names and the first column has labels, select those too. JeffCrunch looks at the first row and column and uses them as the names and the labels when they are words (or dates, for the labels).
2. On the **Insert** tab, in **Charts**, pick a kind: **Column**, **Bar**, **Line**, **Pie**, **Area**, **Scatter**, **Combo**, **Radar**, **Stock**, or **Bubble**. The small arrow beside a kind has its variations, such as stacked columns, a line with markers, a scatter chart of points, of joined points, or of smooth lines, or a radar chart that is plain, has markers, or is filled. A radar chart draws each label as a spoke out from the middle and each series as a closed shape through its numbers on the spokes, so it shows several measures of one thing side by side.
   A **stock** chart shows prices: a line for each category from its highest price to its lowest, with a small dot for the close, or, where there is an open, a bar between the open and the close (light for a rise, dark for a fall). The chart is made from your columns exactly as they come, from left to right, and nothing checks that the numbers suit their place, so put them in this order: high, low, and close; open, high, low, and close; volume, high, low, and close; or volume, open, high, low, and close. If the columns are in another order the chart is still drawn, but the marks mean something else (the dot for the close goes on the third price column, and the box runs from the first price column to the last). With a volume, the volume is columns read on the left axis and the prices are read on a second axis on the right. If the number of columns does not fit the kind, JeffOffice says how many it needs and makes no chart.
   A **bubble** chart shows three numbers for each point: how far across it is (x), how high it is (y), and how big its bubble is (size). Select the cells with the x values in the first column and then, for each series, a column of y values and a column of sizes, so that the columns after the first come in pairs, and a last column left over is a series whose bubbles are all the same size; the same, turned on its side, works in rows, and a header row (or column) of words names the series. With only two columns, every bubble is the same size. A single column or row is refused with a message, and no chart is made. The largest bubble is about a quarter of the height of the chart's plot, and each other bubble is drawn so that its area, not its width, is in proportion to its size. A bubble of size 0, of no size, or of a size that is not a number is not drawn, and neither is a negative one unless you show negative bubbles; a negative bubble that is shown is white with a thin black outline and is as big as its size without the minus sign. The axes are made wide enough that no bubble is cut off, unless you fix them; then the bubbles are cut at the edge of the plot. The **3-D effect** shades each bubble like a ball; the bubbles stay flat circles. To change how the bubbles are drawn, click the **Chart Elements** (+) button and choose **Bubbles**: **Bubble Size Scale** sets how big the largest bubble is, from 0 to 300 percent (100 is the usual size, and the bubbles grow more slowly than the number), **Show Negative Bubbles** draws the bubbles of negative size, and **Size Is the Area** or **Size Is the Width** says what the size is. **Swap Rows and Columns** is not offered for a bubble chart, because its x values, y values, and sizes are not the same kind of cells. Bubble charts are drawn from a part of their bubbles when there are more than a picture can show, and the largest are always kept.
3. For a look at every kind first, choose **More Charts**. The list on the left shows each kind drawn from your cells. **Swap rows and columns** turns the series the other way.

Not sure which kind to pick? Select your cells and choose **Recommended Charts** on the **Insert** tab. JeffCrunch looks at the cells and lists a few kinds that suit them, best first. For example, dates down the side suggest a line, and one column of a few positive numbers with labels suggests a pie. Each kind is drawn from your cells. Pick one and choose **OK**.

If you select only one cell, JeffCrunch charts the block of cells around it that has something in it.

Series run down the columns when the selection has at least as many rows as columns, and along the rows when it has more columns than rows. A pie holds one series. A scatter chart takes its horizontal values from the first column.

Example: you select A1:C4, where A2:A4 hold Q1, Q2, and Q3, B1 and C1 hold East and West, and the rest are numbers. The chart has two series, East and West, and three groups of columns, Q1 to Q3.

## Hide a series for now

Pick a chart. Three small buttons show beside it. The one with a funnel is **Chart Filters**. It lists the chart's series, each with a check. Clear a check to leave that series out of the chart. Check it again to bring it back in the same place. **Undo** works too. A chart always keeps at least one series. A series you left out is still in the file when you save it, and it stays hidden when you open the file, so nothing is lost. Check it again to bring it back. (A doughnut chart shows every series when it is opened.)

## Move and size it

Click a chart, picture, or shape to pick it. Drag it to move it, or drag one of the eight squares on its edge to size it.

- Hold **Alt** while you drag to make an edge line up with the edge of a cell.
- **Snap to Grid** and **Snap to Shape** are on the **Shape Format** tab, and are kept for you, for every workbook. With **Snap to Grid** on, an edge that you drag goes to the nearest edge of a cell. With **Snap to Shape** on, an edge goes to the edge of another object when it is within 6 pixels of it. Only the first 2,000 other objects of a sheet count for **Snap to Shape**. With both on, the edges of cells win, because an object is anchored to cells, and the other objects' edges are not looked at. A change reaches every open window at once.
- **Alt** reverses the snapping that is on for one drag: with **Snap to Grid** or **Snap to Shape** on, holding **Alt** turns snapping off for that drag (it never changes to the other kind), and with both off, **Alt** makes the edges go to cells, as above.
- A turned object is snapped by the outline you see (the smallest box that holds it), not by its frame before it was turned, and so are the objects it snaps to.
- Hold **Shift** while you drag a corner to keep the proportions.
- The arrow keys move it a few pixels at a time. **Ctrl** with an arrow moves it one pixel, **Shift** with an arrow makes it larger or smaller, and **Alt** with an arrow goes to the next edge of a cell.
- **Esc** while you drag puts it back.

Each move or size is one step you can undo. Right-click the object and choose **Properties** to type its **Name** (each object on a sheet needs its own) and its **Alt text** (a short sentence that tells a person who cannot see the object what it shows), to type its size, and to choose what it does when you insert, delete, or resize cells: move and size with the cells, move with them but keep its size, or stay where it is. The choice is saved in the file. **Print this object**, in the same box, turns off the object on the printed pages (it still shows on the screen); the file keeps that choice too.

## Change what a chart shows

When a chart is picked, two buttons appear beside it and a **Chart** tab appears on the ribbon.

- The **+** button (and **Chart Parts** on the tab) turns the chart's title, axes, axis titles, gridlines, legend, and data labels on or off, and says where the legend and the labels go.
- The brush button (and **Colours** and **Looks** on the tab) gives the chart one of JeffCrunch's sets of colours and one of its looks. **Layouts** sets several elements at once.
- **Chart Data** lists the chart's series. You can add, edit, remove, and reorder them, change the cells each one reads, set the cells with the labels, switch the rows and columns, and choose how empty cells and hidden rows and columns are charted.
- **Field Buttons** (in the **+** menu, only for a pivot chart) show small buttons with the names of the fields of the pivot table the chart follows: the report filters under the title, and the rows, values, and columns along the bottom. Turn each kind on or off, or choose **Show All** or **Hide All**. A new pivot chart shows them.
- **Error Bars** (in the **+** menu, for a column, bar, line, area, or scatter chart) draw a small line above and below each point to show how far the real value could be off. Choose **Standard Error**, **Percentage (5%)**, **Standard Deviation**, or **Fixed Value (1)**. Choose **Custom** to use amounts of your own: type the cells that hold the amounts above each point (such as `=Sheet1!$D$2:$D$4`), then the cells for the amounts below. Leave one empty to draw the bars on one side only. The bars change when those cells change. A file that has its own amounts for each point keeps them.
- **Lines** (in the **+** menu, for a line chart) has **Drop Lines**, which run from the highest point of each category down to the axis, **High-Low Lines**, which join the highest and lowest points of each category, and **Up/Down Bars**, which are boxes between the first and last series of each category. An up bar shows that the last series is higher. High-Low Lines and Up/Down Bars need two series or more. Area charts have Drop Lines.
- **Data Table** (in the **+** menu, for a column, line, or area chart) puts a grid of the numbers under the chart, with a column for each category and a row for each series. Its list turns the table on and off, and sets the lines between rows, the lines between columns, the outline, and the legend keys (each series' colour beside its name).
- **Trendline** (in the **+** menu) draws a line fitted to the numbers of each series, so you can see where they are heading. Pick **Linear** for a straight line, **Exponential** for numbers that grow by a steady percent, **Logarithmic** for numbers that rise fast and then level off, **Polynomial** for a curve with bends, **Power**, or **Moving Average**, which draws the average of the last few numbers. **Show Equation** writes the line's formula on the chart, and **Show R-squared** writes how well the line fits (1 is a perfect fit; 0 is no fit at all). The trendline gets its own entry in the legend.
- When a series is drawn against a second vertical axis, the **Axes** and **Axis Titles** menus have **Second Horizontal** and **Second Vertical** entries for it. The **Legend** menu has **Over the Chart**, which lays the legend on the plot instead of beside it.
- **Data Labels** also has **Label Contains** (the value, the category's name, the series' name, the percentage, and the legend key, which is a small square in the colour of the series, in any mix), **Separator** (what stands between them: a comma, semicolon, period, new line, or space), and **Number Format…** (a format code such as 0.0 for the numbers in the labels; leave it empty to show the numbers as they are). **Value From Cells…** shows the words of some cells as the labels, one cell for each point. Type the cells, such as =Sheet1!$D$2:$D$4. The labels change when the cells do. Leave it empty to take them away. Turn off every one of the contents and the labels go away.
- **Format Horizontal Axis…** and **Format Vertical Axis…** on the **Chart** tab open a box for one axis. It sets the lowest and highest values and the major and minor units (each automatic or a number you type), whether the values run in reverse order, the display units (the labels show the numbers divided, such as by 1,000 for thousands, so 30,000 reads as 30; check **Show the units' name on the chart** to print the name, such as Thousands, with the axis title), whether the scale is logarithmic (each mark is a base times the one before, such as 1, 10, 100, and 1000, which suits numbers that differ a lot in size and must all be more than 0), where the other axis crosses it, the number format of its labels, its tick marks, where its labels sit, and how far the labels are turned. Only a number axis has bounds and units.
- **Format Chart Part…** on the **Chart** tab (and in the right-click menu) sets the fill and the line of the chart's page, of the plot (the box the marks stand in), or of one series. For a line, it also sets whether it is smooth and what mark stands at each point. The right-click menu of a chart also has **Swap Rows and Columns** and the two axis commands.
- **Current Selection** lists the parts of the chart: the chart area, the plot area, and each series. Pick one, and **Format Selection** opens the format window at that part. **Reset to Match Style** takes away what was set on the picked part and gives back what the chart's style gives it. For the chart area, that is its fill, its line, and the text colour a look set (the light text of the dark look goes back to the theme's text colour). For the plot area, it is its fill and its line. For a series, it is its colour (the one the chart's Colours choice or style gives it), its outline, its marks as the kind of chart has them, and the colours of its points; a smooth line stays when the kind of chart is a smooth one. It does not change titles, the legend, labels, axes, gridlines, or the data, and it does nothing to a part that already matches. It is one step of Undo.
- **Move Chart…** on the **Chart** tab asks where the chart should go. Choose **New sheet** and type a name, and the chart gets a chart sheet of its own: a sheet that is only a chart, with no cells. Choose **Object in** and pick a worksheet, and the chart goes onto that worksheet. A chart on a chart sheet can only go onto a worksheet, and the chart sheet it leaves is deleted. The chart still reads the cells it read. On a worksheet it keeps its size and its place on the sheet, even where the rows and columns are taller or wider, and it moves and sizes with the cells there as it did. Sheets that are hidden are not offered. It is one **Undo**, even after you saved, unless a sheet was deleted by it. A file in the `.ods` form can't hold a chart sheet, so save a chart sheet in the `.xlsx` form.
- **Chart Title** and **Axis Titles** (in the **+** menu) also have **Title Text…**. Type the words you want. Or type an equals sign and a cell, such as **=Sheet1!A1**, and the title shows what that cell holds. When the cell changes, so does the title. The file keeps the link.
- **Save as Picture…** on the **Chart** tab (and in the right-click menu) saves the picked chart as a **PNG** or **JPEG** picture file, twice as large as it is on the sheet so it stays sharp.
- **Save as Template…** and **Apply Template…** (on the **Chart** tab, in the **Type** group) keep a chart's look in a **.crtx** file and give it to another chart. The look is the kind, the colours, the title and legend settings, the axes, and the fonts. The chart you apply it to keeps its own numbers and the cells it reads. One **Undo** takes the look away again.
- **Chart Kind** changes the kind for the whole chart, or for each series: columns with a line over them, or a series against a second vertical axis.

A reference to cells is written like **Sheet1!$B$2:$B$9**, with the sheet's name in single quotes when it has spaces.

## Sparklines

A sparkline is a tiny chart that fits inside one cell. It shows the trend of a row or a column of numbers right next to them.

1. Select the numbers. For one sparkline per row, select several rows of numbers.
2. On the **Insert** tab, in **Sparklines**, pick **Line**, **Column**, or **Win/Loss**. A **Line** joins the numbers with a line. A **Column** draws a bar for each number. A **Win/Loss** draws a bar up for each number above zero and a bar down for each number below it, all the same size, which suits results that are only good or bad.
3. In the **Create Sparklines** box, check the **Data range** (the cells the sparklines read) and type the **Location range** (the cells they go in). Choose one location cell for each row of data, or for each column of data. If you choose one cell, the sparkline reads all of the data.

The sparklines you make in one step are a group, and they share one look. Click a cell with a sparkline, and the **Sparkline** tab appears.

- **Edit Data** changes the data and the location of the whole group, or the data of the one you clicked. It also says what to do with empty cells (leave a gap, treat them as zero, or join the points across them) and whether to read cells in hidden rows and columns.
- **Type** switches between line, column, and win/loss.
- **Show** marks points: the **High Point**, the **Low Point**, **Negative Points**, the **First Point**, the **Last Point**, and, for a line, **Markers** on every point.
- **Styles** gives the group a set of colours. **Sparkline Colour** sets the colour of the line or bars and the **Weight** (how thick the line is, in points). **Marker Colour** sets the colour of each kind of marked point.
- **Axis** shows a line at zero, plots the numbers right to left, and sets the lowest and highest values of the vertical axis. **Automatic for Each Sparkline** fits each one to its own numbers. **Same for All Sparklines** gives the whole group one scale, so you can compare them. **Custom Value** lets you type a number. **Date Axis…** spaces the points by dates: type the cells that hold the date of each point, and a point with a later date sits farther along. Leave it empty to space the points evenly again.
- **Group** puts the selected sparklines in one group. **Ungroup** gives each its own look. **Clear** takes away the selected sparklines, or their whole groups.

A sparkline follows its cells: insert a row above the data, and it still reads the same numbers. Every change is one step you can undo. Sparklines are saved in the file in the form other spreadsheet programs read.

## Put in a picture, a shape, or a text box

On the **Insert** tab, in **Illustrations**, **Picture** opens a file chooser. Pick a picture file (PNG, JPEG, GIF, BMP, TIFF, or SVG) and it lands on the sheet at the selected cell. A picture wider than 480 dots is made smaller to fit, and keeps its shape. The workbook keeps the picture itself. A picture of a kind the workbook can't hold as it is (an SVG, for example) is kept as a PNG, a plain picture made of dots. A file that is not a picture, or is larger than 16 MB, is turned down with a message. A WMF or EMF file (the picture kinds some older programs make from lines and shapes) is drawn and kept as a PNG too.

**Icons** shows the same window of small line pictures that JeffPub and JeffDeck have, with a box to search them by name. Choose one or more, and each lands on the sheet as a picture, 48 points wide and tall. It is drawn in dark grey at a size that stays sharp when you make it larger. Each one is a single step you can undo.

**Barcode** opens a short menu with two choices. **Barcode** opens a window to make one barcode (**Barcodes From Cells**, below, makes many): book ISBNs (with or without a price), EAN-13, UPC-A, EAN-8, Code 128, Code 39, or a QR code, which holds any text, such as a web address. Choose a **Type**, type the text or digits, and the window shows the barcode as you type, and says in red what is wrong if it can't be made. Click **Insert**, and it lands on the sheet as a picture, one step you can undo. Move it and resize it like any picture. To change it, select it and click **Barcode** again, change the text, and click **Update**; the new barcode takes the old one's place and width. When you save, it is saved as a picture with an SVG that stays sharp, so every program shows it, and JeffCrunch keeps its settings in the file, so it is a barcode you can still edit when you open the workbook in JeffCrunch again.

**Barcode > Barcodes From Cells** (in the same **Barcode** menu) makes a barcode for each filled cell of the selected cells, for a sheet of labels. Select the cells, click it, then choose the type and look in the same window. What you type there is only a sample, because each cell's own text becomes its barcode. The barcodes go in a column just to the right of the selected cells, one under the next, as a single step you can undo. A cell whose text the code can't hold (a letter in an EAN-13, for example) is named in a message and gets no barcode. At most 500 cells are done at once; select fewer if it says there are too many. Each barcode remembers the cell it came from and follows it: when you change that cell, the barcode is made again from the new text, in the same place and at the same size, as its own step that you can undo. The link moves with the cell when you insert or delete rows or columns. If you delete the cell, the barcode keeps the last text it had. When you save, the picture in the file is made from the cell's text as it is then, so other programs show the current value too.

**Shapes** opens a list: rectangle, rounded rectangle, oval, triangle, diamond, arrows, a star, a heart, a cloud, a speech callout, and a line. Pick one and it lands on the sheet in light blue with a darker edge. **Text Box**, in the **Text** group, puts in an empty box with no fill and no edge. Click **Draw Text Box** (the main button, or the first choice in its menu), then drag on the sheet to draw the box. A drag makes a box of the size you drag, but never less than 18 points (0.25 inch) on a side, and a click of less than 4 points gives the usual size. Hold **Shift** to keep the box square. The pointer is a cross until you let go; **Esc**, or any other command, puts the tool down. The box is one step you can undo.

To set how the words sit in a shape or text box, pick it and click **Text Options…** on the **Shape Format** tab. Choose where the words sit up and down, which way the words run (across, or turned a quarter either way, for a shape as for a text box), whether the words shrink when they do not fit, whether the shape is resized to fit its words, whether lines break at the sides of the shape, the four margins, and the number of columns with the space between them. Each change is one step you can undo, and the .xlsx or .ods file keeps it. A shape set to fit its words is made as tall as they need (as wide, for words turned a quarter) when you choose it and when you finish editing its text, in the same step, and it keeps its place on the cells. A line and Text Art do not have this command.

To turn the words of a text box, pick it and click **Text Direction** on the **Shape Format** tab: **Horizontal**, **Rotate all text 90°**, or **Rotate all text 270°**. The words are typed turned, as they are shown, and a workbook saved as an .xlsx or .ods file keeps the direction.

With a shape picked, the **Shape Styles** gallery on the **Shape Format** tab gives it a ready-made look: a fill, an outline, and sometimes a shadow that go together. There are six kinds of look (a light fill, a solid fill, a solid fill with a shadow, an outline alone, a gradient, and a double outline), each in six colours of the workbook's theme. One click is one step you can undo. **Shape Fill** and **Shape Outline** change each part by itself.

## Find free pictures online

**Online Pictures**, in the **Illustrations** group of the **Insert** tab, finds free pictures. They come from two open libraries: Openverse, which searches many collections, and Wikimedia Commons, the library of Wikipedia's pictures.

1. Click **Online Pictures…**. A pane opens on the right.
2. Choose a library, type what you are looking for, and click **Search** (or press Enter).
3. Click a picture to see who made it and what licence it has. A **licence** says how you may use a picture. Click the licence's name to read it.
4. Click **Insert** (or double-click the picture).

**What JeffCrunch sends.** Your search words go to the library you choose, and only when you click **Search** or press Enter. JeffCrunch then asks the library for the small previews of what it found, and for the one picture you insert. Like any web page, the library can see your computer's internet address, and it is told that JeffCrunch is asking. Nothing from your workbook is sent.

The picture lands on the sheet like a picture from a file, and the workbook keeps it. Its title is saved as its **alt text**. Most licences ask you to name the author. When **Add a credit under the picture** is checked, JeffCrunch adds a small text box under the picture with its title, its author, and its licence. You can move, change, or delete it. The picture and its credit go in as one step, so **Undo** takes both back. Check that the licence fits how you will use the picture.

## Add Text Art

**Text Art** is fancy words: letters with colour, an outline, a shadow, or a curved shape.

1. Click **Insert > Text > Text Art**. A gallery of styles opens.
2. Click a style. The words "Your Text Here" land on the sheet in that style.
3. To change the words, pick the Text Art and click **Edit Text…** on the **Shape Format** tab. A box asks for the words, the font, the size, bold, and italic. A bigger size makes the Text Art bigger.
4. On the **Shape Format** tab, **Text Art Styles** gives the letters another style, and **Text Warp** bends the words into a shape, such as a wave or an arch. "Plain" keeps them straight.

Text Art is a shape in the sheet's drawing, with its warp, fill, and outline, so it keeps its look when you save the workbook as an .xlsx file and open it again, in JeffCrunch or in another program. Each change is one step you can undo. A workbook saved as an .ods file keeps its pictures, shapes, text boxes, groups, lines, and Text Art too. Text Art is saved as the fontwork shape that OpenDocument has, with its words, font, fill, outline, and warp, and comes back as Text Art when you open the .ods file again. A few warps that OpenDocument has no shape for (Wave 2, Wave 4, and the bottom and top forms of Inflate and Deflate) are saved as straight words with the same letters and style. Charts are kept in an .ods file too: see below.

## Make pictures smaller

A picture from a camera can be much larger than it shows on the sheet, and it makes the file large. Click a picture, then click **Compress Pictures…** in the **Adjust** group of the **Picture Format** tab. Choose where the workbook will be used: **Commercial printing (300 ppi)**, **Desktop printing (220 ppi)**, or **Web (96 ppi)**. Leave **Apply to all pictures on this sheet** checked to make every picture on the sheet smaller, or clear it to make only the picked picture smaller. **Delete cropped areas of pictures** also takes away the hidden parts you cropped, and the crop is gone. A picture is only replaced when the new one is smaller. Its size, place, name, and alt text stay as they were. Undo (Ctrl+Z) gives the pictures back, and the saved workbook holds only the smaller pictures. Pictures on other sheets are not changed: go to each sheet and do it again. A picture that is a drawing (SVG, EMF, or WMF), or an animation, is left as it is.

Each one is a single step you can undo. The new object is picked, so you can drag it, size it, move it forward or back, give it a name and alt text in **Properties**, or press **Delete**.

## Show a cell's text in a shape or text box

A shape or text box can show what a cell shows, and follow it. Pick the shape, click the **formula bar**, type an equals sign and a cell, and press **Enter**.

- `=B2` links the shape to B2 on this sheet. `=Sheet2!B3` links it to a cell on another sheet. `=Total` links it to a name that stands for one cell.
- The shape then shows the cell's text the way the cell shows it, with its number format. When you change the cell, its format, or a formula it depends on, the shape changes too. Text longer than a cell can hold (32,767 characters) is cut. All the linked shapes of a workbook together show at most 4 MB of text: past that, a shape shows its text cut short.
- With the shape picked, the formula bar shows its link, such as `=Sheet1!$B$2`. Clear the formula bar and press **Enter** to take the link off. The shape keeps the words it shows then.
- Typing words in the shape also takes the link off.
- A link is one cell. A range such as `=A1:B2`, a list, a calculation, or a name that is not a cell is turned down with a message, and the shape keeps its link.
- If the cell's row or column is deleted, or its sheet, the shape shows `#REF!` and keeps the link, as a formula would. Undo brings the cell back.
- Each link, and each time you take one off, is one step you can undo.

The link is saved in an .xlsx file with the text the cell showed, so a program that does not follow links still shows the words, and JeffCrunch opens the file with the link working. OpenDocument has no way to link a text box to a cell, so a workbook saved as an .ods file keeps the words the shape shows at that moment and not the link.

## Change how a picture, shape, or text box looks

Pick a picture and the **Picture Format** tab appears. Pick a shape, a line, or a text box and the **Shape Format** tab appears. Each change is one step you can undo, and the object keeps its name, its alt text, its place, and its order among the other objects.

- **Shape Fill** and **Shape Outline** pick a colour, or none. **Line Style** sets the weight (how thick the line is) and the dashes (solid, dashed, or dotted). A picture has **Picture Border**, which is its outline.
- **Shape Effects** opens **Shadow**, **Reflection**, **Glow**, **Soft Edges**, **Bevel**, and **3-D Rotation**, each with ready-made choices and a first entry, such as **No Shadow**, that takes it off. Pick one to add it. The other effects stay, and so does a shadow the shape takes from the workbook's theme. A shadow, glow, or reflection is drawn whole where it reaches past the shape, in a group and on a printed page too. **Text Effects** gives the words of a shape or text box a **Shadow**, a **Reflection**, or a **Glow**; a shape with no words yet keeps the choice for the words you type in it. An .xlsx file keeps all of these. A copy saved as .xls or .ods tells you what it leaves out.
- **Rotate** turns the object a quarter turn to the right or the left, or flips it over from side to side or top to bottom.
- **Crop**, for a picture, has **Crop With Handles**, which puts black handles on the picture's frame. Drag a handle in to cut off that side, or drag inside the frame to slide the picture within it; the cut part shows shaded, and each drag is one step you can undo. Press **Enter** or **Esc**, or click away, when you are done. A turned or flipped picture can't be cropped with handles. The other choices cut it to a shape of window: square, 4 wide by 3 tall, 3 wide by 4 tall, 16 by 9, or 9 by 16. The cut is made evenly from the middle of what shows, and the picture is made as large as what is left. **Show the Whole Picture** brings back what was cut. **Fill** keeps the frame and cuts the picture so that it covers all of it. **Fit** shows the whole picture, and the frame takes the picture's shape inside the old one. **Crop to Shape** (the gallery beside **Crop**) cuts the picture to a shape such as an oval, a star, or a rounded rectangle; the shape is saved with the picture. The picture file is not changed: the cut part is only hidden.
- **Edit Text** is for shapes and text boxes. Type the words, and choose how they sit across and up and down, the size, bold or regular, and whether they wrap to the shape or stay on one line. For Text Art it asks for the words, the font, the size, bold, and italic instead.
- **Selection Pane** opens a list of every object on the sheet by name, the one in front first. Click a name to pick that object, which helps when objects hide each other. Clear the box beside a name to hide the object. A hidden object is not drawn, not printed, and not picked by a click, but it stays in the list. Check the box to show it again. **Show All** and **Hide All** set every box at once. **Bring Forward** and **Send Backward** move the object in the list. Each of these is one step you can undo.
- **Properties** sets the size, the name, the alt text, and what the object does when cells are moved or made larger. It also has a **Locked** box. On a sheet that is protected, a locked object can't be changed or hidden; on a sheet that is not protected, the box does nothing.

## Cut, copy, and paste an object

A picture or shape is copied and pasted the same way as a chart. A shape that uses something other than a picture from the workbook, such as a link to a file, can't be copied, and JeffCrunch tells you why.


Copy a chart and paste it into the same workbook, on any sheet: the copy reads the same cells as the first. Paste it into another workbook and it keeps the numbers it showed but no longer reads cells, because the cells it would read there are not the ones it was made from.

## Pick several objects, group them, and line them up

Click one object, then hold Shift or Ctrl and click another to pick it too. Click a picked one again with Shift or Ctrl to let it go. Picked objects each get a dashed frame. You can also choose **Select Objects** on the **Shape Format** tab and drag a box over empty cells: every object that fits wholly inside the box is picked. Press Esc, or choose **Select Objects** again, to go back to picking cells. Press Delete to remove all the picked objects in one step.

With two or more picked, the **Shape Format** tab has these in the **Arrange** group:

- **Group** joins the picked shapes, pictures, and lines into one object. It moves and sizes as one, and the file keeps it as a group. A chart can't be put in a group.
- **Ungroup** takes a picked group apart. Each part goes back where it is on the sheet.
- **Align** lines up the picked objects: **Align Left**, **Align Centre**, **Align Right**, **Align Top**, **Align Middle**, and **Align Bottom**. They line up with the edge or middle of the whole set. **Distribute Horizontally** and **Distribute Vertically** space three or more objects evenly between the two at the ends.

Group, Ungroup, and each Align choice are one step that you can undo.

## Name it

With an object picked, the name box shows its name. Type a new name there and press **Enter**. Undo puts the old name back, and the new name is saved in the file.

## Delete it

Press **Delete** with the object picked. Undo brings it back.

## What is saved

Everything above is saved in the file in the form other spreadsheet programs read, so a chart you make here opens there the same way. A chart that came from another program with something JeffCrunch cannot keep when it rewrites a chart (error bars, a three-dimensional chart) can still be moved, sized, and deleted, but its elements and data are not changed here.

## Put in an object

An **object** holds its own file inside the workbook, so the app that made it can open it again. It shows a picture of itself, but it is not a picture: it stays an object when you move it, size it, copy it, or save the workbook.

1. Click **Insert**, then **Object**, and choose **From JeffCrunch Range**, **From JeffCrunch Chart**, or **From JeffWrite Page**.
2. Pick the file, and the range or the page number if the box asks for one. If you copied one in the other app, the box offers to use it.
3. The object goes in at the selected cell. Drag it to move it, and drag a handle to size it. A range, chart, or page that you size is drawn again at its new size, so it stays sharp. Press **Delete** to take it away. Each one is a single step of Undo.

To put in what you copied in another app, click the arrow under **Paste** and choose **As Object**.

**Double-click** an object to open it in the app that made it. Save it there, and the object here shows the change as one step of Undo. A cell you were typing in is left as it is. A copy you paste is an object of its own: changing one does not change the other. The same goes for a sheet you copy: its objects are copies, and the copy of the sheet keeps them.

**File**, then **Info**, then **Objects** lists every object in the workbook. Select one to open it, turn it into a plain picture, or delete it.

An object made in another program shows as the picture its file keeps, whatever kind of picture that is. You can pick it, move it, size it, line it up with other objects, and delete it, and it moves with the cells as your own objects do. You can't edit it here, put it in a group, or change its place in the order of the objects. It is saved just as the file had it, with only its place changed if you moved it. An object an .ods file held works the same way. Saved as an .xlsx or .ods file, your objects are in the standard form other programs read. When an .ods file is written for an object whose picture can't be drawn, the object is kept without a picture.

## Diagrams from other programs

A **diagram** is a picture of boxes and arrows, such as a process, that another program made. JeffCrunch shows a diagram from the picture of it that the file keeps beside it. Click it to pick it, and drag it to move it. When you save the file, the diagram is written back just as it was, so the program that made it can still change it.

JeffCrunch cannot change what is inside a diagram yet, and a diagram can't be copied or put in a group. If the file keeps no picture of a diagram, JeffCrunch shows a plain grey box that says it is a diagram.

## Charts in .ods files

A workbook saved as an .ods file keeps its charts: columns, bars, lines, areas, pies, doughnuts, scatter charts, radar charts, bubble charts, and stock charts of high, low, and close or of open, high, low, and close, each with its series and the cells they read (on this sheet or another), categories, title, legend, axes (titles, least and greatest value, number format), data labels, colours, and place. An .ods file made by another program opens with its charts, drawn from the cells they read. What an .ods chart has no place for is left out and named when you save: the 3-D effect, the size scale, negative bubbles, and size as width of bubble charts, trendlines, error bars, secondary axes (so a stock chart with a volume is saved with its volume on the first axis, and opens as columns), and the extra looks of a single point. Charts of kinds JeffCrunch does not draw open as columns of their values.
