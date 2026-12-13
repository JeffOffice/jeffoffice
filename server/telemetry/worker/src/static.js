// Fixed pieces of the pages: the style sheet, the map script, the public page, and the footer links.
// Copied from the Python collector's text so the pages look the same. Only the sentences about
// how the country is found differ: Cloudflare tells the program, and no list is kept here.

export const FOOTER_LINKS = `<a href="https://www.jeffoffice.com/privacy/">Privacy notice</a> · <a href="https://www.jeffoffice.com/terms/">Terms of service</a> · <a href="https://github.com/JeffOffice/jeffoffice/blob/main/LICENSE">License (GNU GPL version 3)</a> · <a href="https://www.jeffoffice.com/third-party/">Third-party licenses</a> · <a href="https://github.com/JeffOffice/jeffoffice/tree/main/server/telemetry">This service's source code</a>`;

export const ABOUT = `<!doctype html><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="color-scheme" content="light dark"><title>JeffOffice usage statistics</title>
<style>:root{--bg:#f6f7f9;--text:#1c1d1f;--muted:#5f6368;--link:#1f63c6;--card:#fff;--border:rgba(0,0,0,.12)}
@media (prefers-color-scheme:dark){:root{--bg:#161718;--text:#ececec;--muted:#a3a7ad;--link:#7fb0f5;--card:#1f2022;--border:rgba(255,255,255,.12)}}
body{margin:0;background:var(--bg);color:var(--text);font:400 16px/1.6 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif}
main{max-width:42rem;margin:0 auto;padding:1.5rem 1rem 2rem;overflow-wrap:anywhere}
h1{font-size:1.5rem;font-weight:500;line-height:1.25;margin:0 0 1rem}h2{font-size:1.1rem;font-weight:500;margin:1.6rem 0 .5rem}
a{color:var(--link)}code{font-size:.9em}ul{padding-left:1.2rem}li{margin:.3rem 0}
footer{color:var(--muted);font-size:.85rem;margin-top:2rem;padding-top:1rem;border-top:.5px solid var(--border)}</style>
<main>
<h1>JeffOffice usage statistics</h1>
<h2>Why we collect this</h2>
<p>JeffOffice is made by a small team, and these numbers are how we learn what matters to the people who use it. They show us which features get used, so we can improve them first and keep them working well. They show us which versions and systems are in use, so we know what to test and when it's safe to stop supporting an old one. Crash reports show us where a program stopped, so we can fix the problem, often before anyone writes to us. The country count tells us which languages to add next.</p>
<p>We don't sell this data, share it, or use it for advertising. It's optional: you can turn it off at any time in File &gt; Options.</p>
<h2>What's sent</h2>
<p>The JeffOffice apps (JeffPub, JeffDeck, JeffWrite, and JeffCrunch) share one choice about this, asked in setup or when one of them first starts, and changed
under File &gt; Options in any of them. When it's on, each of them sends the following once a day while it's in
use, and once more the day it's updated:</p>
<ul><li>a random number made up when JeffOffice was installed, which says nothing about you or your computer
(every app sends the same number, so someone who uses several is one person here);</li>
<li>which app it comes from, its version, your operating system and its version,
and your computer's language;</li>
<li>how many times it was started, and how many times each of its commands was used
(for example "opened a .pub file" in JeffPub, "opened a .pptx file" in JeffDeck, "saved a .xlsx file" in JeffCrunch, or "exported a PDF").</li></ul>
<p>Never your files, their names, or anything in them. When a statistics message arrives, Cloudflare, which runs
this service, tells the program which country the connection came from. The program keeps only the country
(for example "DE") and never reads the address of the connection. It doesn't keep or log the address, and doesn't send it anywhere.
Everything is deleted after 24 months.
The numbers show how many people use each app and which parts matter most to them.</p>
<h2>Crash reports</h2>
<p>If usage statistics are on and one of the apps crashes, it sends a crash report the next time it starts.
The report says where in the program it stopped (the names of program files, and numbers that give
a position in each), what kind of failure it was (a number), the day it happened, which app it was and its
version, your operating system, and the same random number as above. It never includes your documents, their
names or contents, anything you typed, or anything that was in your computer's memory. If you turn
usage statistics off, no crash reports are sent either.</p>
<p>More, including how to have your records deleted: the <a href="https://www.jeffoffice.com/privacy">JeffOffice privacy notice</a>.</p>
<p>The program that collects all of this is part of JeffOffice's source:
<a href="https://github.com/JeffOffice/jeffoffice/tree/main/server/telemetry">server/telemetry</a>.</p>
<footer><a href="https://www.jeffoffice.com/privacy/">Privacy notice</a> · <a href="https://www.jeffoffice.com/terms/">Terms of service</a> · <a href="https://github.com/JeffOffice/jeffoffice/blob/main/LICENSE">License (GNU GPL version 3)</a> · <a href="https://www.jeffoffice.com/third-party/">Third-party licenses</a> · <a href="https://github.com/JeffOffice/jeffoffice/tree/main/server/telemetry">This service's source code</a></footer></main>
`;

export const STYLE = `
:root{color-scheme:light dark;--bg:#F5F6F8;--card:#fff;--text:#1C2230;--muted:#5A6477;--border:#D9DEE7;--bar:#2a78d6;--track:#EBEFF5;
--up:#17703A;--down:#B3261E;--chip:#fff;--chip-on:#2a78d6;--chip-on-text:#fff;--link:#1F63B8;--nodata:#E3E7ED;--line:#fff;--gray:#8C95A6;
--r0:#d6e6f9;--r1:#a3c6f0;--r2:#5a9ae6;--r3:#2a78d6;--r4:#174a85;
--c-jeffpub:#2a78d6;--c-jeffdeck:#eb6834;--c-jeffwrite:#1baf7a;--c-jeffcrunch:#eda100}
@media (prefers-color-scheme:dark){:root:not([data-theme=light]){--bg:#0F141C;--card:#171E2B;--text:#E6EAF2;--muted:#9DA8BC;--border:#2C3649;
--bar:#3987e5;--track:#232D40;--up:#5CD08A;--down:#FF8A80;--chip:#171E2B;--chip-on:#3987e5;--chip-on-text:#0C1118;--link:#7FB0F5;--nodata:#222B3C;--line:#171E2B;--gray:#7C879A;
--r0:#0c2a4d;--r1:#174a85;--r2:#2a78d6;--r3:#5a9ae6;--r4:#9cc3f0;
--c-jeffpub:#3987e5;--c-jeffdeck:#d95926;--c-jeffwrite:#199e70;--c-jeffcrunch:#c98500}}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--text);font:400 15px/1.45 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif}
main{max-width:68rem;margin:0 auto;padding:1rem}
h1{font-size:1.4rem;font-weight:500;margin:0}h2{font-size:.95rem;font-weight:500;margin:0 0 .6rem}
a{color:var(--link)}
.head{display:flex;flex-wrap:wrap;gap:.5rem 1rem;align-items:center;justify-content:space-between;margin-bottom:1rem}
.head .right{display:flex;flex-wrap:wrap;gap:.5rem 1rem;align-items:center}
.chips{display:flex;flex-wrap:wrap;gap:.35rem}
.chips a{padding:.2rem .75rem;border-radius:999px;border:.5px solid var(--border);background:var(--chip);color:var(--text);text-decoration:none}
.chips a[aria-current]{background:var(--chip-on);border-color:var(--chip-on);color:var(--chip-on-text);font-weight:500}
.muted{color:var(--muted)}.small{font-size:.8rem}
.card{background:var(--card);border:.5px solid var(--border);border-radius:12px;padding:.9rem 1rem;margin-bottom:1rem;min-width:0}
.two{display:grid;grid-template-columns:minmax(0,2fr) minmax(0,1fr);gap:1rem;margin-bottom:1rem}.two .card{margin:0}
@media (max-width:42rem){.two{grid-template-columns:1fr}}
.cards{display:grid;grid-template-columns:repeat(auto-fit,minmax(10.5rem,1fr));gap:1rem;margin-bottom:1rem}.cards .card{margin:0}
.tablewrap{overflow-x:auto}table{border-collapse:collapse;width:100%}
td,th{padding:.45rem .5rem;border-bottom:.5px solid var(--border);text-align:left;vertical-align:middle}
th{font-weight:500;color:var(--muted);font-size:.8rem}tr:last-child td{border-bottom:0}
td.r,th.r{text-align:right;font-variant-numeric:tabular-nums}
.app{white-space:nowrap}.sw{display:inline-block;width:10px;height:10px;border-radius:3px;margin-right:.5rem}
.delta{display:block;font-size:.75rem;color:var(--muted)}.up{color:var(--up)}.down{color:var(--down)}
table.dl .app{white-space:normal}table.dl .delta{white-space:nowrap}
td.spark svg{width:160px;height:30px}
@media (max-width:32.5rem){td.spark,th.spark{padding-left:.2rem;padding-right:.2rem}td.spark svg{width:64px;height:24px}td.spark circle{display:none}td,th{padding-left:.3rem;padding-right:.3rem}}
svg{display:block;max-width:100%}
.mapbox{position:relative;aspect-ratio:2/1;width:100%;margin-bottom:.4rem}.mapbox svg{position:absolute;inset:0;width:100%;height:100%}
.mapbox p{position:absolute;inset:0;margin:0;display:flex;align-items:center;justify-content:center;text-align:center;padding:1rem}.mapbox p[hidden]{display:none}.sphere{fill:none}.c{fill:var(--nodata);stroke:var(--line);stroke-width:.4}
ul.rows{list-style:none;margin:0;padding:0}
ul.rows li{display:grid;grid-template-columns:minmax(2.5rem,40%) minmax(0,1fr) auto;gap:.5rem;align-items:center;padding:.18rem 0}
ul.rows.wide li{grid-template-columns:minmax(2.5rem,62%) minmax(0,1fr) auto}
ul.rows .l{overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
ul.rows .n{text-align:right;font-variant-numeric:tabular-nums;color:var(--muted)}
ul.rows .t{height:8px;background:var(--track);border-radius:0 4px 4px 0}
ul.rows .t span{display:block;height:100%;background:var(--bar);border-radius:0 4px 4px 0}
code{font-size:.9em}summary{cursor:pointer;color:var(--link)}details{margin-bottom:1rem}details .card{margin-top:.6rem}
footer{color:var(--muted);font-size:.8rem;margin:1.2rem 0 .5rem}
`;

export const MAP_JS = `
document.addEventListener('DOMContentLoaded',function(){
 var el=document.getElementById('map'),status=document.getElementById('map-status');
 if(!el)return;
 function fail(){if(status&&!status.hidden)status.textContent='The map could not load (it needs scripts from cdn.jsdelivr.net). The list beside it shows the same numbers.'}
 if(!window.d3||!window.topojson){fail();return}
 var timer=setTimeout(fail,15000);
 var data=JSON.parse(document.getElementById('country-data').textContent);
 fetch("https://cdn.jsdelivr.net/npm/world-atlas@2.0.2/countries-110m.json").then(function(r){return r.json()}).then(function(w){
  var feats=topojson.feature(w,w.objects.countries).features.filter(function(f){return +f.id!==10});
  function draw(){
   var cs=getComputedStyle(document.documentElement),ramp=[0,1,2,3,4].map(function(i){return cs.getPropertyValue('--r'+i).trim()});
   var max=d3.max(Object.values(data),function(d){return d[0]})||1;
   function color(n){return ramp[Math.min(4,Math.floor(5*Math.sqrt(n/max)))]}
   var land={type:'FeatureCollection',features:feats};
   var path=d3.geoPath(d3.geoNaturalEarth1().fitSize([960,480],land));
   var svg=d3.select(el);svg.selectAll('*').remove();svg.attr('viewBox','0 0 960 480');
   svg.selectAll('path.c').data(feats).join('path').attr('class','c').attr('d',path)
    .style('fill',function(f){var d=data[+f.id];return d?color(d[0]):null})
    .append('title').text(function(f){var d=data[+f.id];return f.properties.name+': '+(d?d[0]:0)});
  }
  draw();
  matchMedia('(prefers-color-scheme: dark)').addEventListener('change',draw);
  clearTimeout(timer);if(status)status.hidden=true;
 }).catch(function(){clearTimeout(timer);fail()});
});
`;

export const ATLAS_SCRIPTS = ["https://cdn.jsdelivr.net/npm/d3@7.9.0/dist/d3.min.js", "https://cdn.jsdelivr.net/npm/topojson-client@3.1.0/dist/topojson-client.min.js"];

// The stats page's footer sentence about the country (the Python collector named its own list here).
export const COUNTRY_SOURCE = "Each message's country comes from Cloudflare when the message arrives.";
