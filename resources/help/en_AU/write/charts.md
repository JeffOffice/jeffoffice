# Charts
<!-- keywords: chart, charts, graph, column chart, bar chart, line chart, pie chart, doughnut, area, scatter, insert chart, chart data, edit data, chart title, legend, data labels, chart type, chart format, axes, axis title, gridlines, chart style, chart parts, layouts, colors, looks, chart data, swap rows and columns, chart kind, format axis, error bars, trendline, chart filters, chart elements, colours -->

A **chart** turns numbers into a picture, such as columns, a line, or slices of a pie. This topic shows how to put a chart in a document, how to type its numbers, and how to change how it looks.

## Put a chart in

1. Put the caret where the chart should go.
2. Click **Insert > Chart**, and pick a kind: column, stacked column, 100% stacked column, bar, stacked bar, line, line with markers, pie, doughnut, area, stacked area, scatter, radar, radar with markers, filled radar, high-low-close, open-high-low-close, volume-high-low-close, volume-open-high-low-close, bubble, or bubble with 3-D effect.

A **stock** chart shows prices: a line for each category from its highest price to its lowest, with a small dot for the close, or, where there is an open, a bar between the open and the close (light for a rise, dark for a fall). The chart is made from your columns exactly as they come, from left to right, and nothing checks that the numbers suit their place, so put them in this order: high, low, and close; open, high, low, and close; volume, high, low, and close; or volume, open, high, low, and close. If the columns are in another order the chart is still drawn, but the marks mean something else (the dot for the close goes on the third price column, and the box runs from the first price column to the last). With a volume, the volume is columns read on the left axis and the prices are read on a second axis on the right. If the number of columns does not fit the kind, JeffOffice says how many it needs and makes no chart.

A **bubble** chart shows three numbers for each point: how far across it is (x), how high it is (y), and how big its bubble is (size). In JeffCrunch, select the cells with the x values in the first column and then, for each series, a column of y values and a column of sizes, so that the columns after the first come in pairs, and a last column left over is a series whose bubbles are all the same size (the same, turned on its side, works in rows). With only two columns, every bubble is the same size. A single column or row is refused with a message, and no chart is made. In Write, Deck, and Pub, **Edit Data** lists the x numbers first and then, side by side, each series' y numbers and its sizes. The largest bubble is about a quarter of the height of the chart's plot, and each other bubble is drawn so that its area, not its width, is in proportion to its size. A bubble of size 0, of no size, or of a size that is not a number is not drawn, and neither is a negative one unless you show negative bubbles; a negative bubble that is shown is white with a thin black outline and is as big as its size without the minus sign. The axes are made wide enough that no bubble is cut off, unless you fix them; then the bubbles are cut at the edge of the plot. The **3-D effect** shades each bubble like a ball; the bubbles stay flat circles. To change how the bubbles are drawn, click the **Chart Elements** (+) button and choose **Bubbles**: **Bubble Size Scale** sets how big the largest bubble is, from 0 to 300 percent (100 is the usual size, and the bubbles grow more slowly than the number), **Show Negative Bubbles** draws the bubbles of negative size, and **Size Is the Area** or **Size Is the Width** says what the size is. **Swap Rows and Columns** is not offered for a bubble chart, because its x numbers, y numbers, and sizes are not the same kind of numbers. Changing a chart to a bubble chart puts its points by its category numbers (or 1, 2, 3 for words) and gives them one size, and changing it back keeps the sizes. Bubble charts are drawn from a part of their bubbles when there are more than a picture can show, and the largest are always kept.

A **stacked** chart piles the series on top of each other. A **100% stacked** chart makes each stack the same height, so you see shares. A **scatter** chart puts each point where its two numbers say.

The chart comes in with sample numbers, in line with the text, like a large letter. The **Chart Format** tab opens.

## Bring in a chart from a file

Put the caret where the chart should go, click **Insert > Chart > From File**, and pick a presentation (.pptx), a document (.docx), or a workbook (.xlsx). If the file holds one chart, it goes in. If it holds more, a list shows where each one is (the slide, the sheet, or the paragraph it follows), and you pick one and click **OK**. At most the first 200 charts are listed, and the list says when there are more.

- The chart goes in line with the text, as one step to undo.
- A chart from a presentation or a document comes with its workbook. When the grid can hold its numbers, **Edit Data** changes the cells, the same as for any chart that has a workbook.
- A chart from a workbook comes with the numbers it shows, not the workbook's cells, and the status bar tells you so. When the grid can hold those numbers, **Edit Data** changes them here, and never the workbook.
- The chart is a copy. No link to the file is kept, and a later change to the file does not reach it. A workbook that the chart names by a file name or a web address is never opened: the chart keeps the numbers it shows.
- A document keeps at most 300 chart workbooks, and 64 MB of all their parts. A chart past that comes with the numbers it shows, and the status bar says so.
- Some charts come in read-only: the chart is shown as it is, its numbers can't be changed here, and the status bar says why. The commands for its numbers are dimmed, and their tips say the same.
- A chart of a kind that can't be drawn yet is listed, but picking it puts nothing in, and a message says so.

## Type your own numbers

Select the chart and click **Chart Format > Edit Data**. A table opens.

- The first column holds the words under the points (the **categories**), such as the months.
- The first row holds the name of each **series**, which is one set of numbers, such as one product.
- The other cells hold the numbers.

Click **Add Row** or **Add Column** for more, or **Remove Last Row** or **Remove Last Column** for fewer. Click **OK**. If a cell is not a number, the chart is not changed, and the status bar tells you which row. A chart can have up to 200 categories and 24 series.

For a scatter chart, the first column holds the numbers that place the points from left to right.

A chart you make here also keeps a small workbook (a spreadsheet file) inside your file, with the same words and numbers, so another program can open the chart's data. The words in a chart keep at most 256 characters, and a line break or another control character becomes a space. When you choose **Done** in the sheet of a chart's data and a name or word the chart reads is longer than that or has a line break, a note says so and tells you the chart will show it as one line; the cells keep what you typed, and choosing **Done** again goes on. A series with no name is named **Series1**, **Series2**, and so on. When the document already holds the most workbooks it keeps, the status bar says a chart could not keep its workbook, and the chart keeps its numbers inside itself.

With **Track Changes** on, a chart you put in with **Insert > Chart** or **From File** is one inserted change, like a picture you paste: a bar shows in the margin, **Reject** takes the chart away, and **Accept** keeps it. If you had text selected, that text is a deleted change beside it, and each is accepted or rejected on its own.


## Charts with a workbook: formulas allowed

A chart that has a workbook behind it (one made here, or one that came with its workbook) opens that workbook as a sheet when you click **Edit Data** on the **Chart** tab or the **Chart Format** tab. Type in any cell, use the formula bar above the cells, and use the tabs if the workbook has more than one sheet. A number the chart reads may be a formula, such as `=SUM(B2:B5)`, or a reference to a cell on another sheet of the same workbook. Click **Done** and the chart shows what the cells hold now. The workbook, with its formulas, and the chart's numbers go in together as one step to undo. **Cancel** or **Esc** changes nothing.

The sheet never opens another file and never fetches anything from the web. A very large workbook is not opened as a sheet. If you add a row or column above or inside the cells the chart reads, the chart follows them. If you add, take away, rename, or move a sheet, or take away the cells the chart reads, the sheet says so and **Done** waits until you undo it.

The cells the chart reads are marked in colour, and a line over the cells names them. To add a series to a chart made here, fill the column just right of the last series, with its name on top and a number under it. To add a point, fill the row just below the last one. Choose **Done** and the chart takes it in. To take away the last series or point, empty its column or row. A gap, an empty column or row in between, is not taken in, and a blank cell, or an error such as #DIV/0!, is a gap in the chart.

**Select Data** and **Swap Rows and Columns** stay available for a chart made here as long as its cells are side by side like this. They make the workbook again from the numbers the chart holds, so a formula becomes its result (Undo gives it back). If you move the cells apart, for example by putting a column between two series, **Done** says so first and lets you go back. A series you hid with the chart filter stays hidden when you edit the data, and the sheet shows all of its cells.

## Charts saved by another program

Some charts that other programs saved keep their numbers in a small **workbook** (a spreadsheet file) stored inside your file. Select such a chart and click **Chart Format > Edit Data**. The table shows the cells of that workbook that the chart reads. Change a number, a name under a point, or the name of a series, and click **OK**. The change goes into the workbook and into the chart together, as one step to undo, so other programs show the new numbers too.

You cannot add or remove a row or a column of such a chart, and **Chart Data** and **Swap Rows and Columns** are dimmed, because the chart is tied to those cells. The same is true when the chart reads cells in another file, in a block that is not one column or one row, or in cells that hold a formula, a date, or words where a number should be. The command is dimmed, and its tip says why.

## Change how it looks

These commands are on the **Chart Format** tab. Each one is a single step to undo, and the chart keeps its colours and the rest of its look.

- **Change Chart Type** turns the chart into another kind with the same numbers. Changing to a stock kind needs the chart's series to be in the order that kind asks for; if they are not, it tells you the order and leaves the chart as it is.
- **Chart Title** shows or hides the title. **Edit Chart Title** changes its words.
- **Legend** is the key that says which colour is which series. Put it at the right, top, left, or bottom, or take it off.
- **Axes** shows or hides the line of words under the chart (the **categories**) and the line of numbers beside it (the **values**), and sets a title for each. A pie chart has no axes.
- **Gridlines** draws faint lines across the chart to help your eye follow the numbers. The **major** lines sit at the main numbers on the side, and the **minor** lines sit between them.
- **Chart Styles** picks one of eight overall styles.
- **Data Labels** writes each number on its column, point, or slice.
- **Wrap Text**, **Alt Text**, and **Height** and **Width** work as they do for pictures. See [Add and change pictures](pictures).

## The Chart tab

Select a chart and the **Chart** tab opens beside the **Chart Format** tab. Everything on it changes the chart in one step you can undo.

- **Chart Parts** adds, takes away, or places a part of the chart: **Axes**, **Axis Titles**, **Chart Title**, **Data Labels** (what they hold, where they go, and the mark between them), **Gridlines**, **Legend**, **Error Bars** (short bars that show how far a number may be off), **Lines** (drop lines, high-low lines, and up and down bars), **Data Table** (a grid of the numbers under the chart, with a column for each category; its list turns the table on and off, and sets the lines between rows, the lines between columns, the outline, and the legend keys, which show each series' colour beside its name; it is offered for column, line, and area charts), and **Trendline** (a line that shows where the numbers are heading, with its equation if you want it).
- **Layouts** sets several parts at once, such as the title, legend, labels, and gridlines.
- **Colours** gives the series a new set of colours. **Looks** gives the whole chart a look, such as plain, clean, dark, or soft.
- **Swap Rows and Columns** turns the numbers around: the series become the words under the points, and those words become the series.
- **Chart Data** lists the series. Check the ones to draw, change their names, and move them up or down.
- **Edit Data** opens the table of numbers.
- **Chart Kind** shows a picture of each kind. Pick one kind for the whole chart, or pick a kind for each series, such as columns with a line over them.
- **Format Chart Part** sets the fill and the line of the chart's page, of the plot (the box the marks stand in), or of one series. For a line, it also sets whether it is smooth and what mark stands at each point.
- **Current Selection** lists the parts of the chart: the chart area, the plot area, and each series. Pick one, and **Format Selection** opens the format window at that part. **Reset to Match Style** takes away what was set on the picked part and gives back what the chart's style gives it. For the chart area, that is its fill, its line, and the text colour a look set (the light text of the dark look goes back to the theme's text colour). For the plot area, it is its fill and its line. For a series, it is its colour (the one the chart's Colours choice or style gives it), its outline, its marks as the kind of chart has them, and the colours of its points; a smooth line stays when the kind of chart is a smooth one. It does not change titles, the legend, labels, axes, gridlines, or the data, and it does nothing to a part that already matches. It is one step of Undo.
- **Format Horizontal Axis** and **Format Vertical Axis** set the lowest and highest numbers, the size of each step, the order, where the other axis crosses, the look of the numbers, and the tick marks.

## The buttons beside a chart

Three small buttons stand at the right of a selected chart.

- **Chart Elements** (the plus) opens the same menu as **Chart Parts**.
- **Chart Colours and Styles** (the brush) lists the colour sets and looks.
- **Chart Filters** (the funnel) lists the series. Uncheck a series to leave it out of the picture. The file still keeps it, so it comes back when you check it again. A chart always keeps at least one series in view.

## Saving a chart in an OpenDocument file

If you save the document as an **OpenDocument text** file (`.odt`), each chart goes in as an object of its own, and opens again as a chart you can change. The kind, numbers, title, legend, labels, colours, axes, gridlines, up to four trendlines for each series, and error bars all stay. A few parts do not fit that format, such as a data table, drop lines, high-low lines, up and down bars, and error bars whose amounts you typed. JeffWrite lists what was left out when you save.

## Charts in other documents

JeffWrite shows the charts that a document holds, and keeps them as they were. It can change the kind, title, legend, and labels of a chart it can write whole. If a chart has parts JeffWrite does not change, such as special effects, it says so and leaves the chart alone. If a chart reads its numbers from a worksheet kept with it, you can change everything but the numbers.
