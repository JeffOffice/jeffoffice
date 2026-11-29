# Print, PDF, and slide pictures
<!-- keywords: print, printer, printing, copies, collate, collated, selection, last page first, reverse, zoom, slides, notes pages, handouts, outline, pdf, export, picture, png, jpeg, jpg, gif, tiff, tif, bmp, svg, vector, image, notes master, handout master, range, hidden slides, frame, grayscale, black and white, print preview, paper, letter, a4, password, encrypt, protect with a password, margins, page margins, blank space, printer properties, printer settings, print comments, comments page, high quality, ink, open the pdf after saving, pdf properties, greyscale -->

You can print your presentation, save it as a PDF, or save a slide as a picture. All three are on the File screen.

## Print

1. Press Ctrl+P, or click **File > Print**.
2. Next to the **Print** button, set **Copies**. Choose a **Printer**: the list ends with **Save as PDF**, which makes a PDF file in place of paper. With more than one copy, **Collated** prints the whole set again for each copy (1, 2, 3, then 1, 2, 3), and with it off each page's copies come out together (1, 1, 2, 2, 3, 3). A PDF file is made once, whatever the number of copies. **Printer Properties…** opens your system's print window for that printer, with its own options (the tray, the quality); what you choose there is kept for the job, and the copies, collating, paper, and grey come back to this page. **Paper** sets the size of the sheet; **As the slides say** is the usual choice.
3. Under **Print what**, choose what comes out: **Slides**, **Notes Pages**, **Outline**, or **Handouts** with 1, 2, 3, 4, 6, or 9 slides per page.
4. For handouts of 4 or more, **Order** says whether the slides run across the page and then down (**Horizontal**) or down and then across (**Vertical**).
5. Under **Range**, choose **All slides**, **Current slide**, or **Selection** (the slides selected in the slide sorter, or the slide you are on when you are not in the sorter), or choose **Slides** and type the numbers in the box: slide numbers and ranges with commas between them, such as 1-3, 5.
6. Check what you need: **Last page first** (the sheets come out in reverse order, so a stack comes out in order; on both sides of the paper a front stays with its back, so slides 1 to 4 come out as 3 and 4, then 1 and 2; it is dimmed when you print on both sides by hand), **Print hidden slides**, **Frame slides** (a thin line around each slide), and **Greyscale**.
7. Under **Sides**, choose **Print on one side**, **Print on both sides, flip on long edge** (pages that turn like a book), or **Print on both sides, flip on short edge** (pages that turn like a notepad), or **Print on both sides by hand**. The first two are dimmed when your printer can't print on both sides. Point at one to see why. **By hand** is for such a printer: JeffDeck prints the first, third, fifth, and so on of the pages, then a message asks you to turn the stack over and put it back in the printer. When you click **OK**, it prints the others, last page first. With one page there is nothing to turn over. JeffDeck remembers your choice.
8. **Print comments** puts the pages of the slide's review comments after each slide that has any, for slides and notes pages. It lists who wrote each comment and what it says, with the replies under it. A comment or reply that does not fit on a page goes on to the next page of comments, so none is cut. A slide has at most 20 pages of comments; if there are more, the last page says how many comments are left out. A slide with no comments has no extra page. The names are left out when **Remove personal information from this file when saving** is on in the options, or when you removed it with **Inspect Document**. Handouts and the outline do not have comment pages.
9. **High quality** makes a page that is printed as pixels (greyscale and pure black and white, which a printer can't always draw itself) at 600 to the inch, not 300. It takes longer and more memory, and a colour page, which is printed as lines and letters, is not changed by it. A page that would be more than 80 million pixels at 600 to the inch (a very large custom slide size) is made at 300 to the inch, and the Print page says so.
10. **Printer Properties…** opens your computer's own settings window for the printer (the paper tray, the print quality, and so on). What you choose there comes back to this page, and the job is printed with those settings. The button is not shown when your computer has no such window, or when **Save as PDF** is chosen. With **Save as PDF** chosen, **Open the PDF after saving** shows: tick it to have the file opened in the program your computer uses for PDF files. It is off until you tick it.
11. Click **Print**. For a PDF file, JeffDeck asks for a name. A PDF file has no sides.

Ink you kept from a slide show is part of the slide, so it prints with the slide. Slides have no text margins, so the Print page has no margin boxes.

The preview on the right shows each page that will come out, with arrows to move from page to page. **Zoom** above it makes the page larger than the size that fits; scroll to see the rest. It is drawn the same way the page is printed. JeffDeck remembers your choices for next time.

## What each choice prints

- **Slides** prints one slide on each page, in the slide's own shape. The paper turns sideways for a wide slide.
- **Notes Pages** puts a slide at the top of a page with its speaker notes below it.
- **Handouts** put a grid of slides on each page, with a header and footer that hold the title, the date, and the page number. With 3 to a page, there are lines beside each slide to write on.
- **Outline** prints the number and title of each slide, then its body text, indented by level.

Notes pages, handouts, and the outline print on letter or A4 paper, whichever your region uses, held upright. A handout prints wide if its handout master says Landscape. The places of the slide, notes, header, date, footer, and page number come from the notes master and the handout master, which you change in **View > Master Views**. Hidden slides are left out unless you check **Print hidden slides**.

## Save as a PDF

Click **File > Export > Export to PDF**. A window asks what to include: the same **Print what**, **Order**, and **Range** choices as printing, and the same three check boxes. It shows how many pages the file will have. Click **Export…**, then choose a name and a place.

The PDF has real text, with the fonts inside it, so it looks the same on every computer. Its title is the presentation's title, or the file's name. It also carries the author, subject, and keywords of the presentation's properties, the date it was made, and JeffDeck as the program that made it; the author, and a title made from the file's name, stay out when personal information is removed. The window has **Print comments** too, and **Open the PDF after saving**, which opens the finished file in your computer's PDF program (off until you tick it; if your computer will not open the file, the status bar says so, and the file is saved all the same).

**Document structure tags for accessibility** (on by default) makes a *tagged* PDF: each slide's title is a heading, its objects are in the order a screen reader reads them (the slide's reading order), pictures and shapes have their alt text, and a table is a table. **Create bookmarks** (on by default) puts a bookmark in the PDF for each slide, with the slide's title, or "Slide 3" for a slide with none. The outline layout has neither.

Check **PDF/A, for keeping for a long time** to make a PDF/A-1b file. Every font is inside the file, and transparent effects are flattened, so the slides look the same in years. The tags and bookmarks stay in it. A PDF with a password can't be a PDF/A file, so choosing a password turns PDF/A off.

## Send a presentation by email

Click **File > Export > Make an Email**. Choose the presentation as a file, or as a PDF. JeffDeck makes a message file (.eml) with it attached and asks where to save it. Nothing is sent. Open the file in your email program, add who it is for, and send it. A presentation that has a password is attached with the password still on it. A PDF can have a password of its own.

## Protect a PDF with a password

In the **Export to PDF** window, click **Encrypt with a password…**. Type the password twice. Anyone who opens the PDF then has to type it. The password really protects the file: the pages are scrambled with strong encryption (AES-256), and nobody can read them without it.

You can also check **Restrict printing, copying, and editing**, give a second password, and choose what is allowed. Those limits are only a request. Most PDF readers honour them, but they don't stop anyone who wants to get around them, so don't count on them to keep a file private.

A forgotten password can't be recovered, so keep it somewhere safe. The password is used for that one PDF and is never saved.

When you insert a PDF that has a password as a picture, JeffDeck asks for the password. If it is wrong, it asks again; click **Cancel** to stop. The slide gets a copy of the page that needs no password. If the PDF's owner asks that it not be copied, JeffDeck places it all the same and shows a note saying so; that request is not a lock.

## Save a slide as a picture

Click **File > Export > Export Slide as Picture**. JeffDeck saves the slide you are on as a PNG, JPEG, GIF, TIFF, BMP, or SVG picture. The kinds with pixels (all but SVG) are 1920 pixels across, on a white background. A GIF has at most 256 colours, so a photo in it may look rougher.

An **SVG** picture is a drawing, not pixels. It is as sharp at any size, the letters are saved as shapes so any computer shows the same ones, and the pictures on the slide are inside the file. A slide that uses a few effects, such as a soft shadow, may look a little different in an SVG.

JeffDeck suggests the presentation's name and the slide's number as the file name.

To save the whole presentation as a new presentation of pictures, click **Save as Presentation of Pictures**. Choose the width of each picture (1920 pixels at first) and whether to include hidden slides, then choose where to save the new file. JeffDeck makes a presentation of the same size with a slide for each of yours, each slide holding one picture that fills it. The slide's title becomes the picture's alt text, and the slide's notes go with it. It looks the same everywhere, and its text can't be changed. If the pictures would come to more than a presentation can hold (512 MB in all), JeffDeck says so and saves nothing; use a smaller width or fewer slides.

To save every slide, click **Save Slides as Pictures** next to it. Choose the picture type (PNG, JPEG, GIF, TIFF, BMP, or SVG) and a folder. JeffDeck makes one file for each slide, named **Slide 1**, **Slide 2**, and so on. The **Width** box sets the pixels across and is not used for SVG.

## A picture that is too complex to draw

A drawing (SVG) or PDF page that would take JeffDeck more than a few seconds to draw is not drawn: a grey box stands in its place, in print and in exported files too, and the picture stays in the presentation as it was. Before it prints, makes a PDF, saves slide pictures, or sends a PDF by email, JeffDeck asks once, naming how many there are, so you can cancel or go on.

## Related

- [The File screen](file-screen)
- [Speaker notes](notes)
- [Add, change, and delete slides](slides)
