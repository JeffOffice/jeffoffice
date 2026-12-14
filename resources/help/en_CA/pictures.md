# Add and adjust pictures
<!-- keywords: picture effects, shadow, reflection, glow, soft edges, bevel, 3-D rotation, reset picture and size, photo, image, insert picture, crop, clip art, PDF page, jpg, png, svg, recolor, alt text, caption, placeholder, graphics manager, online pictures, link to file, linked picture, insert and link, embed, missing picture, relink -->

A picture sits inside a frame. You can crop the picture, and move or resize the frame.

## Insert a picture from a file

1. Click **Insert > Illustrations > Pictures**.
2. In the **Insert Picture** window, choose a file. JeffPub opens PNG, JPEG, GIF, BMP, TIFF, WebP, SVG, WMF, EMF, ICO, and PDF files.
3. Pick **Insert**, **Link to File**, or **Insert and Link** in the **Insert as** box, which sits with the file list and can be reached with the Tab key. **Insert** is chosen each time the window opens. See "Link a picture to its file," below.
4. Click **Open**.

The picture lands in the middle of the page. You can also drag a picture file onto the page, which always uses **Insert**.

JeffPub reads picture files up to 256 MB. A bigger file is refused, and so is an empty file or anything that is not an ordinary file on disk, such as a device or a pipe. The message says JeffPub can't read it as a picture.

If you choose several pictures at once, they line up as thumbnails on the scratch area, the grey space beside the page. Drag the ones you want onto the page.

If a PDF has more than one page, the **Insert PDF Page** window shows each page. Pick one and click **OK**.

A drawing (SVG) or a PDF page that would take JeffPub more than a few seconds to draw, such as one with a very large number of soft shadows or see-through layers, is not drawn. A grey box with the words "This picture is too complex to draw." shows in its place, in print and in exported files too, and JeffPub says so once in the status bar. The picture itself is not lost: it stays in the publication, and saving keeps it exactly as it was. Drawings that take a while but are drawn are kept once drawn, so showing them again is quick. The Design Checker lists each one ("A picture is too complex to draw and will print as a grey box."), and before you print or export, JeffPub asks once, naming how many there are, so you can cancel or go on. In a frame too small for the words, only the picture mark shows. A JPEG photo that would take far longer to open than a real photo does, because it is saved in so many passes (scans) or is mostly a very large file, is treated the same way: it is kept as it is, shows as the same grey box, and is not opened. A real photo is nowhere near the limit: a 100-megapixel photo saved in 10 passes in a 40 MB file opens, and so do 24-megapixel and 50-megapixel photos like it (the slowest file that is let through opens in about 3 seconds). A photo in a PDF page counts the same way: a page holding a photo with that many passes is not drawn, and shows as the grey box. A full-colour photo of more than about 100 megapixels that is saved in several passes would need more than 1 GB of memory to open, so it is not opened either. The most any of the photos we tried used was 14 passes, and none of them was refused.

## Link a picture to its file

**Insert** puts a copy of the picture inside the publication. That copy goes wherever the publication goes, but a publication with many large photos gets large too. A link keeps the photos in their own files instead.

- **Insert** copies the picture into the publication. This is the usual choice.
- **Link to File** keeps only the file's location and a small preview, no more than 512 pixels on its longest side. The picture on the page, and in a print, a PDF, or an e-book, comes from the file at full quality. If the file is moved or deleted, the page shows the small preview instead.
- **Insert and Link** does both. The publication keeps the whole picture and the link. When you open the publication and the file has changed, JeffPub reads it again and replaces its copy.

JeffPub remembers the file's full location, and also where it is compared with the publication, such as "the Photos folder beside it". If you move the publication and its pictures together, the second one wins, so the pictures are found again. Keep the folders as they were.

JeffPub opens a linked picture's file by itself only when the file is in the publication's folder or in a folder inside it. A picture linked to a file anywhere else shows its saved preview, blurry, and is marked **Not updated**, until you select it and click **Update Link** in the Graphics Manager. This keeps a publication someone sends you from reaching into your computer. To have pictures load on their own, keep them in the publication's folder.

The **Graphics Manager** shows whether each picture is **Embedded**, **Linked**, **Missing**, **Modified**, or **Not updated**, and has buttons to update a link, point it at another file, or turn it into a copy. See [Graphics Manager](graphics-manager).

When you save a publication as a `.pub` file, make a Pack and Go file, or send it by e-mail, JeffPub puts each linked picture into the file in full, so it does not depend on files that stay behind. If a linked file is missing then, or the picture is **Not updated**, its small preview goes in instead. A `.pub` file you open never has links: its pictures come in as copies.

## Add a picture placeholder

A placeholder is an empty frame that saves a spot for a picture. Click **Insert > Illustrations > Picture Placeholder**, then double-click the frame and choose a file. The picture fills the frame, and the edges that stick out are hidden. An empty placeholder does not print.

## Find free pictures online

Click **Insert > Illustrations > Online Pictures**. The **Online Pictures** pane searches two free libraries of openly licensed pictures: Openverse, which covers many collections, and Wikimedia Commons, the library of Wikipedia's pictures.

1. Choose a library, type what you're looking for, such as "red barn", and press Enter.
2. Click a picture to see who made it and its licence. A licence is the set of rules for using the picture. Most ask you to name the author.
3. Click **Insert**. JeffPub puts the picture on the page and uses its title as its alt text. With **Add a credit under the picture** checked, a line such as "Red barn" by Pat Lee, CC BY 2.0 goes under it.

Your search words go to the library you chose. Check that each picture's licence fits how you'll use it.

A search shows up to 24 pictures. JeffPub uses only secure (https) web addresses from a library, and it leaves out a picture whose address is not one. From Wikimedia Commons, a picture wider than 1,920 pixels comes as a copy that wide, not the original upload. A download over 50 MB, or one that takes too long, is stopped, and the pane says that the picture couldn't be downloaded or loaded.

## Crop a picture

Cropping hides the edges of a picture.

1. Click the picture, then click **Picture Format > Crop > Crop**.
2. Drag a handle to hide part of the picture. Drag the picture to slide it inside the frame.
3. Click **Crop** again, or press **Esc**.

Also in the **Crop** group: **Aspect Ratio** cuts the frame to a shape such as a square, 4 wide by 3 tall, or 16 by 9, around its middle (the picture stays where it is on the page), **Fit** shows the whole picture in its frame, **Fill** fills the frame, **Crop to Shape** trims to a shape such as an oval, and **Clear Crop** shows the whole picture again.

## Change how a picture looks

On the **Picture Format** tab, use the **Adjust** group:

- **Remove Background**: takes the background off a picture, such as the plain wall behind a person or the white around a logo. Click the picture, then click **Remove Background**. JeffPub finds the colours along the edges of the picture and tints in pink what looks like background. If it took too much or too little, click **Mark Areas to Keep** or **Mark Areas to Remove** on the **Background Removal** tab and drag over the picture; where two marks meet, the one you drew last wins. **Keep Changes** (or Enter) ends it and keeps the result, and **Discard All Changes** (or Esc) puts everything back. The whole session is one step to undo. The picture is never cut: click **Remove Background** again to keep marking, or **Reset Picture** to bring the whole picture back. A very large picture shows a box with **Cancel** while JeffPub works. Drawings made of lines and shapes (SVG) and animated pictures can't have their background removed. A .jpub file keeps the removal so you can edit it again. **Reset Picture** takes off the removal made here; **Change Picture** is not available while you mark. Going to another page, deleting the picture, or saving ends Remove Background and keeps what you marked. A .pub file and a PDF, web page, or e-book hold only the finished picture, and Check Compatibility says so for .pub. The finished picture is saved at the size it is shown, so it can look soft if another program enlarges it, and JeffPub rebuilds it from the original each time you save here.
- **Corrections**: pick a brightness and contrast pair, from minus 40 to plus 40 percent, or **Sharpen** or **Soften** (25% and 50% each way). **Format Object…**, at the bottom of the menu, has sliders.
- **Recolor** also has five choices of **Temperature**: negative is cooler and bluer, positive is warmer and redder.
- **Artistic Effects**: shows a small sample of your picture in each effect (**Blur**, **Pencil Greyscale**, **Glow Edges**, and **Mosaic**). Pick one to use it, or **No Artistic Effect** to take it off. Each choice is one undo step and **Reset Picture** takes it off. The picture itself is never changed. In a .pub file the finished picture is saved, and **Check Compatibility** says the effect can't be changed there. An effect does not take the original picture out of the file: **Blur** and **Mosaic** do not hide anything from a person who gets the file, because the original is still in it. To take the original out, choose **File**, then **Info**, then **Inspect Publication**, and click **Remove Originals** next to **Original pictures kept under picture effects**. The picture then keeps only its finished look, and **Reset Picture** can no longer bring the original back. The same list has **Cropped-away parts of pictures**: a cropped picture still holds the parts you cropped out of sight, and **Remove Cropped Parts** cuts each picture down to what shows, so the page looks exactly as before (a picture with an effect is first made into its finished picture, and a picture that is drawn smaller than it is stored is left as it is, and the list says so). While an effect is still being worked out, a **Blur** or **Mosaic** picture shows as a flat patch of its average colour, never as the picture it hides, and the slide show, printing, and saving wait until it is done.
- **Recolor**: make the picture Greyscale, Sepia, Washout, Black and White, or an accent tint. **Set Transparent Colour** makes the colour in the picture's top-left corner see-through.
- **Transparency…**: fade the whole picture.
- **Reset Picture**: takes off every change on this list, and the picture's border, shape, and effects. The crop goes too, so the frame shows the whole picture. Click the arrow beside it for **Reset Picture & Size**, which also puts the picture back to the size it has in its file.
- **Compress Pictures…**: shrink the file by lowering detail to 300, 220, or 96 ppi (pixels per inch). By default it changes every picture and deletes cropped areas.
- **Convert to Shapes**: turns an SVG picture (a drawing made of lines and shapes) into shapes you can edit, cut where the drawing clips them. Text and pictures inside it are left out.

## Picture styles, borders, and effects

Use the **Picture Styles** group on the **Picture Format** tab:

- The **gallery** shows about two dozen ready-made looks: frames, shadows, reflections, soft edges, rounded and oval shapes, a turn in space, a glow, and bevels. A bevel is a slanted edge that makes the picture look raised. Each tile shows your colours. Click one to give the picture that look. A style sets the shape, the border, and the effects together, and replaces the ones the picture had. The crop, the size, and the colours stay.
- **Picture Border** sets the colour, the **Weight** (how thick the line is), and the **Dashes** (a solid, dotted, or dashed line). **No Outline** takes the border off.
- **Picture Effects** opens **Shadow**, **Reflection**, **Glow**, **Soft Edges**, **Bevel**, and **3-D Rotation**. Each has ready-made choices. Pick one to add it. The other effects stay. Choose the first entry, such as **No Shadow**, to take one off. **More Effects Options…** opens **Format Object**.

Each is one step to undo.

## Caption, alt text, and swapping

- **Picture Format > Picture Styles > Caption** adds a text box under the picture.
- Alt text is a short description for people who cannot see the picture, such as screen reader users. Right-click the picture, choose **Format Object…**, open the **Alt Text** tab, and type in **Alternative text**.
- **Picture Format > Insert > Change Picture** puts another file in the same frame. The frame keeps its size, its place, and its look: the border, the shape, the effects, and the colour changes. If the new picture is the same shape as the old one, the crop stays too. If it is a different shape, it fills the frame. Click the arrow beside **Change Picture** and choose **From Clipboard** to use the picture you copied instead of a file; it does the same, and is off when the clipboard holds no picture.
- To trade two pictures, drag one onto the other. When the tip says **Release to swap the pictures**, let go: the pictures change frames, and the frame you dragged goes back where it was. Or hold Shift, click both, and click **Swap**. Hold Ctrl while you drag to copy a picture instead. A copy you let go over another picture stays where you put it, and nothing swaps.

## Insert a worksheet

A worksheet is a small grid of cells, with numbers, text, and formulas, that sits on a page. To add one, click **Insert > Tables > Worksheet**, then point at the grid to choose how many columns and rows it shows, and click. You can also use the arrow keys to choose and press **Enter**. The worksheet is put in the middle of the page, and it opens at once, so you can start typing. The most the grid offers is 10 columns by 8 rows; you can type past that once the worksheet is in.

The other choices in the **Worksheet** menu are **Blank Worksheet**, which makes one 7 columns by 10 rows, and **From Clipboard**, which puts in a worksheet copied from JeffWrite, JeffDeck, or JeffCrunch. JeffPub keeps a worksheet in its own file. A .pub file keeps only its picture. The insert and the typing that follows are two steps in the undo list: undo once to take back the typing, and again to take the worksheet out.

To keep a worksheet's look, copy a range in JeffCrunch and use **From Clipboard**: fonts, colours, borders, number formats, column widths, row heights, and merged cells come along. Formulas are pasted as their values. A worksheet keeps what you type and the formats you apply to it when you save the file. A file type that cannot keep a worksheet keeps only its picture, and **Check Compatibility** says so.

## Edit a worksheet on the page

A worksheet that was pasted onto the page as an object (from JeffDeck or JeffWrite) opens right where it is. Double-click it, or select it and press **Enter**, and its cells appear over the page, with the name box and the formula bar above them. Click a cell and type. To finish, press **Esc**, click anywhere outside the worksheet, or choose a command of the page (Save, Print, and the other file commands end it first): the page keeps what you did, as one step you can undo. While the worksheet is open, the ribbon shows the worksheet's own **Home** tab, with its **Font**, **Alignment**, **Number**, **Cells**, and **Editing** groups, in place of the usual tabs, and the usual tabs come back as they were when you finish. Cut, Copy, and Paste of the window are turned off meanwhile, because they work on the page; press **Esc** first to use them there. While you are typing in a cell, **Esc** gives that entry up and leaves the worksheet open, and every other way of finishing keeps the entry. If the changes can't be kept (the file would be too large), JeffPub says so and lets you keep editing or finish without them. A worksheet that is turned, flipped, or cropped, one on a master page, and one in a group can't be edited this way, and JeffPub says which. JeffPub has no Insert Object command for worksheets yet, and a .pub file keeps only the worksheet's picture.

## See every picture

Click **View > Show > Graphics Manager** to list every picture in the **Graphics Manager** pane. Select one, then click **Go to** to jump to it, **Save As…** to save a copy, or **Replace…** to choose another file. For linked pictures it also has **Update Link**, **Change Link…**, and **Embed Picture**. See [Graphics Manager](graphics-manager).

## Related

- [Graphics Manager](graphics-manager)
- [Draw shapes and lines](shapes)
- [Move, align, group, and layer objects](arrange)
- [The Picture Format tab](tab-picture-format)
