// Seconds each family of commands took in the two "every command" checks (JP_CHECKS_TIMES, Linux, Dec 14 2026; JeffCrunch: the mean of two runs), for dealing the families to the parts of a
// JO_APPCHECK_SHARD run (ownsCommand in appchecks.cpp): the parts then take about the same time. A family not listed counts as the average; a stale weight only
// unbalances the parts, every command is still run in exactly one part. "(top)" is the commands whose id has no dot. To measure again:
// JP_CHECKS_TIMES=1 ./<program> everyCommandOnABlankDocument everyCommandOnADocumentFromAFile, and add up the TIME lines by the id up to its last dot.
static const char kWeightsJeffCrunch[] =
    "breaks=37 cells=2 cells.delete=2 cells.insert=1 chart=4 chart.area=1 chart.bar=1 chart.bubble=2 chart.column=1 chart.line=2 chart.pie=1 chart.radar=2 "
    "chart.scatter=1 chart.stock=1 chartdesign=4 comments=5 cond=3 cond.bar.0=1 cond.bar.1=1 cond.bar.2=1 cond.bar.3=1 cond.bar.4=1 cond.bar.5=1 "
    "cond.icons=6 cond.scale=3 data=24 design.themes=1 edit=17 edit.autosum=1 edit.clear=2 equation=2 equation.pick.accent=1 equation.pick.bracket=1 "
    "equation.pick.fraction=1 equation.pick.function=2 equation.pick.integral=1 equation.pick.limit=1 equation.pick.matrix=1 equation.pick.op=2 "
    "equation.pick.operator=1 equation.pick.radical=1 equation.pick.script=1 equation.structure=3 file=9 fill=19 filter=3 find=5 fmt=69 fmt.accounting=1 "
    "fmt.border=17 fmt.merge=3 fmt.turn=2 fmt.underline=1 format=8 formulas=48 help=2 hf=22 hf.footer=3 hf.header=3 insert=24 insert.control=2 "
    "insert.object=1 insert.shape=5 insert.textBox=1 link=2 margins=23 notes=4 object=33 object.dir=2 object.textArt.warp=27 orient=22 outline=18 page=1 "
    "pagesetup=1 paste=26 pivot=96 pivot.blank=22 pivot.grand=19 pivot.layout=2 pivot.repeat=21 pivot.style=33 pivot.sub=21 printarea=1 protect=1 review=7 "
    "sheet=4 sheetopt=1 size=25 sort=2 spark=5 spark.axis=2 spark.empty=5 spark.insert=1 spark.show=5 spark.type=5 style=1 table=7 titles=1 view=35 win=1 "
    "zoom=23";
static const char kWeightsJeffWrite[] =
    "arrange=3 arrange.align=2 arrange.connect=4 arrange.distribute=1 arrange.flip=1 chart=5 chart.axis=4 chart.axisTitle=2 chart.grid=6 chart.legend=10 "
    "chart.style=16 chart.type=34 chartdesign=17 design=1 design.pageColor=1 design.spacing=18 design.themes=1 design.watermark=2 edit=29 equation=1 "
    "equation.pick.accent=2 equation.pick.bracket=1 equation.pick.fraction=1 equation.pick.function=2 equation.pick.integral=1 equation.pick.limit=1 "
    "equation.pick.matrix=1 equation.pick.op=2 equation.pick.operator=1 equation.pick.radical=1 equation.pick.script=1 equation.structure=2 fields=7 "
    "file=12 fmt=18 fmt.case=7 graphics=1 graphics.change=1 help=1 hf=10 insert=10 insert.chart=9 insert.control=2 insert.cover=3 insert.dropCap=1 "
    "insert.equation.design=4 insert.object=1 insert.ready=1 insert.special=6 insert.textBox=15 insert.worksheet=1 layout=19 layout.columns=19 "
    "layout.hyphenation=7 layout.lineNumbers=18 layout.margins=1 layout.sectionBreak=1 layout.size=21 list=2 list.level=2 ls=1 ls.1=1 ls.2=1 mail=9 "
    "mail.finish=2 mail.recipients=1 mail.rule=4 mail.type=2 outline=1 outline.level=1 para=5 para.border=2 pic.sharpen=25 pic.temperature=23 picture=6 "
    "picture.aspect=4 picture.correct=1 picture.correct.brightness=1 picture.correct.contrast=1 picture.order=2 picture.recolor=5 picture.wrap=5 "
    "picture.wrap.side=6 pn=1 refs=18 refs.addText=1 refs.bibliography=1 review=18 review.balloons=18 review.show=2 review.view=18 shape=9 shape.dash=9 "
    "shape.direction=5 shape.gradient=2 shape.rotate=7 shape.textArt.warp=33 shape.weight=1 shape.weight.0=1 shape.weight.1=1 shape.weight.2=1 "
    "shape.weight.4=1 style=8 table=10 table.align=3 table.border=3 table.direction=2 table.look=2 table.style=2 view=6 view.pageMovement=17 win=2 zoom=2";
static const char kWeightsJeffPub[] =
    "arr=6 arrowEnd=3 arrowStart=3 bevel=7 biz=1 border=1 case=5 chart=2 chart.axis=1 chart.axisTitle=1 chart.grid=2 chart.legend=6 chart.style=8 "
    "chart.type=15 chartdesign=6 cols=6 comment=2 corr.-20=1 corr.-40=1 corr.0=1 corr.20=1 corr.40=1 dash=3 dropcap=1 edit=10 equation=1 "
    "equation.pick.accent=1 equation.pick.bracket=1 equation.pick.fraction=1 equation.pick.function=1 equation.pick.integral=1 equation.pick.limit=1 "
    "equation.pick.matrix=1 equation.pick.op=1 equation.pick.operator=1 equation.pick.radical=1 equation.pick.script=1 equation.structure=1 file=11 fill=1 "
    "fit=4 fmt=12 glow=6 help=1 ins=10 insert.chart=3 lig=1 line=1 list=1 ls=1 ls.1=1 ls.2=1 margins=7 mm=6 mp=1 numspacing=1 numstyle=1 obj=1 page=4 "
    "para=12 pd=10 pic=3 pic.aspect=2 pic.sharpen=6 pic.temperature=7 recolor=2 refl=6 rev=4 rot3d=6 sel=1 shadow=6 shape=6 soft=6 spacing=1 ss=4 style=1 "
    "tb=2 tb.dir=7 tb.refl=1 tbl=4 tbmargin=2 textstyle=3 valign=1 view=12 wa=1 waalign=7 waspace=6 weight=1 weight.0=1 weight.1=1 weight.2=1 weight.4=1 "
    "win=1 wrap=1 zoom=2";
