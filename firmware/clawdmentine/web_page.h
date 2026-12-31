#pragma once
static const char WEB_PAGE[] = R"HTML(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Clawdmentine</title>
<style>
:root{
  color-scheme:light dark;
  --bg:#fff8f6;--card:#fff;--well:#fff1eb;--hov:#ffeae1;--track:#fee2d7;
  --ink:#271812;--soft:#57423c;--line:#dec0b7;--edge:#94705f;
  --or:#993915;--or2:#b9502b;--sel:#ffeae1;--sel-ink:#5d1800;
  --teal:#266867;--teal-bg:#abebe9;--teal-ink:#003736;
  --amber:#d48216;--red:#ba1a1a;--green:#3f8f47
}
@media(prefers-color-scheme:dark){:root{
  --bg:#191210;--card:#241b17;--well:#2f231e;--hov:#3a2b25;--track:#3d2d26;
  --ink:#fff3ea;--soft:#c2afa6;--line:#46352e;--edge:#93766a;
  --or:#f08a62;--or2:#d96e46;--sel:#4a2b1f;--sel-ink:#ffd8c8;
  --teal:#4db6b3;--teal-bg:#1c3d3c;--teal-ink:#abebe9;
  --amber:#f0b34c;--red:#ff7362;--green:#6fd46e
}}
*{box-sizing:border-box}
[hidden]{display:none!important}
body{margin:0;background:var(--bg);color:var(--ink);font:15px/1.45 ui-rounded,"SF Pro Rounded","Segoe UI",system-ui,sans-serif;-webkit-font-smoothing:antialiased}
main{max-width:560px;margin:0 auto;padding:24px 16px 68px;display:flex;flex-direction:column;gap:16px}
header.top{display:flex;align-items:center;justify-content:space-between;gap:12px}
.id{display:flex;align-items:center;gap:12px;min-width:0}
.ava{width:48px;height:48px;border-radius:999px;background:var(--sel);border:1px solid var(--line);display:grid;place-items:center;flex-shrink:0}
.ava svg{width:38px;height:38px;display:block}
h1{font-size:26px;line-height:1.15;letter-spacing:-.02em;margin:0;font-weight:800}
.id>div:last-child{min-width:0}
@media(max-width:400px){h1{font-size:21px}.id{gap:8px}.ava{width:40px;height:40px}.ava svg{width:32px;height:32px}}
@media(max-width:340px){h1{font-size:19px}.pill{padding:5px 8px}}
.st{display:flex;align-items:center;gap:6px;margin-top:2px;font-size:14px;color:var(--soft)}
.dot{width:8px;height:8px;border-radius:999px;background:var(--or2);flex-shrink:0}
.pill{padding:5px 12px;border-radius:999px;background:var(--teal-bg);color:var(--teal-ink);border:1px solid var(--line);font-size:12px;font-weight:600;white-space:nowrap;flex-shrink:0}
.pill.warn{background:var(--sel);color:var(--sel-ink)}
section{background:var(--card);border:1px solid var(--line);border-radius:20px;padding:16px;display:flex;flex-direction:column;gap:12px}
.sh{display:flex;align-items:center;justify-content:space-between;gap:8px}
h2{font-size:18px;line-height:1.25;margin:0;font-weight:700}
.ic{width:20px;height:20px;color:var(--soft);flex-shrink:0;fill:none;stroke:currentColor;stroke-width:1.9;stroke-linecap:round;stroke-linejoin:round}
.ic.or{color:var(--or)}.ic.tl{color:var(--teal)}
p{margin:0}.soft{color:var(--soft);font-size:15px;line-height:1.45}
.uwrap{display:flex;flex-direction:column;gap:12px}
.urow{display:flex;flex-direction:column;gap:5px}
.umeta{display:flex;justify-content:space-between;align-items:baseline;gap:8px;font-size:14px}
.umeta b,.num{font-variant-numeric:tabular-nums}
.bar{height:10px;border-radius:999px;background:var(--track);overflow:hidden}
.bar i{display:block;height:100%;border-radius:999px;background:var(--or2);width:0;transition:width .25s cubic-bezier(.2,0,0,1)}
.bar.wk i{background:var(--teal)}
button,input,select,textarea{font:inherit;color:inherit;border:1px solid var(--edge);border-radius:12px;background:var(--well);padding:10px 12px;min-height:44px;transition:background .12s ease-out,border-color .12s ease-out,transform .08s ease-out}
input,select{font-size:16px}
::placeholder{color:var(--soft);opacity:1}
button{cursor:pointer;font-weight:600;font-size:15px;display:inline-flex;align-items:center;justify-content:center;gap:8px}
button:hover{background:var(--hov)}
button:active{transform:translateY(1px);background:var(--sel)}
button.on{background:var(--sel);color:var(--sel-ink);border-color:var(--or)}
button.main{background:var(--or);color:#fff;border-color:var(--or);width:100%}
button.main:hover{background:var(--or2);border-color:var(--or2)}
@media(prefers-color-scheme:dark){button.main{color:#191210}}
:focus-visible{outline:3px solid var(--or);outline-offset:2px}
.g2{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:8px}
.g3{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:8px}
@media(min-width:480px){.g3{grid-template-columns:repeat(4,minmax(0,1fr))}}
.row{display:flex;gap:8px;align-items:center}.row>input{flex:1;min-width:0}
.sep{border-top:1px solid var(--line);padding-top:12px;display:flex;flex-direction:column;gap:6px}
.fld{display:flex;flex-direction:column;gap:5px}
.fline{display:flex;align-items:center;justify-content:space-between;gap:12px}
label{font-size:15px;font-weight:600}
input[type=text],input[type=time],input[type=password],input:not([type]),select{width:100%}
input[type=range]{width:100%;padding:0;border:0;background:transparent;accent-color:var(--or);cursor:pointer}
label.chk{display:flex;align-items:center;gap:8px;font-weight:400;font-size:15px;min-height:44px;cursor:pointer}
label.chk input{width:22px;height:22px;min-height:0;accent-color:var(--or);margin:0}
textarea{width:100%;height:64px;font:12px/1.45 ui-monospace,Consolas,monospace;white-space:pre;overflow:auto;resize:none}
ol{padding-left:20px;margin:0;display:flex;flex-direction:column;gap:8px;font-size:15px}
code,.mono{font:13px/1.4 ui-monospace,Consolas,monospace;overflow-wrap:anywhere}
.note{border-radius:12px;padding:12px;background:var(--well);border:1px solid var(--line);display:flex;flex-direction:column;gap:4px;font-size:15px}
.note.good{background:var(--teal-bg);color:var(--teal-ink);border-color:var(--teal)}
.addr{font-size:19px;font-weight:700;overflow-wrap:anywhere}
a{color:var(--or)}
.list{display:flex;flex-direction:column;gap:6px}.list:empty{display:none}.list button{justify-content:flex-start;text-align:left}
input[type=file]{width:100%;min-width:0;padding:6px;font-size:14px;cursor:pointer}
input[type=file]::file-selector-button{font:inherit;font-weight:600;color:inherit;background:var(--card);border:1px solid var(--edge);border-radius:8px;padding:6px 12px;margin-right:10px;cursor:pointer}
#upmsg{font-size:14px;font-weight:600}
.chips{display:flex;flex-wrap:wrap;gap:8px}.chips:empty{display:none}
.chips button{min-height:44px;padding:8px 14px;max-width:100%;overflow-wrap:anywhere;border-radius:999px}
#msg{position:fixed;left:50%;bottom:20px;transform:translateX(-50%);background:var(--ink);color:var(--bg);padding:10px 18px;border-radius:999px;font-size:14px;font-weight:600;opacity:0;transition:opacity .2s;pointer-events:none;box-shadow:0 6px 20px rgba(0,0,0,.18)}
</style></head><body><main>

<header class="top">
  <div class="id">
    <div class="ava" aria-hidden="true">
      <svg viewBox="0 0 40 40">
        <defs><radialGradient id="cg" cx="35%" cy="30%" r="70%"><stop offset="0%" stop-color="#ffb878"/><stop offset="55%" stop-color="#e97848"/><stop offset="100%" stop-color="#aa4020"/></radialGradient></defs>
        <circle cx="20" cy="22" r="14.5" fill="url(#cg)"/>
        <ellipse cx="14.5" cy="15.5" rx="3.5" ry="2.2" transform="rotate(-28 14.5 15.5)" fill="#ffe6c8" opacity=".55"/>
        <path d="M20 9.5C15 5 10.5 6 13.5 10.5C15.5 11.5 18 10.5 20 9.5Z" fill="#43852f"/>
        <path d="M20 9.5C25 4.5 31 6.5 27.5 11C25 12 22 10.8 20 9.5Z" fill="#6ec249"/>
        <ellipse cx="14.8" cy="22" rx="2.3" ry="3.4" fill="#1e1310"/><circle cx="15.4" cy="20.8" r=".9" fill="#fff9f2"/>
        <ellipse cx="25.2" cy="22" rx="2.3" ry="3.4" fill="#1e1310"/><circle cx="25.8" cy="20.8" r=".9" fill="#fff9f2"/>
        <ellipse cx="11.2" cy="25.5" rx="2.2" ry="1.2" fill="#ff7d78" opacity=".55"/>
        <ellipse cx="28.8" cy="25.5" rx="2.2" ry="1.2" fill="#ff7d78" opacity=".55"/>
        <path d="M17.4 25.8Q20 28.4 22.6 25.8" stroke="#1e1310" stroke-width="1.7" fill="none" stroke-linecap="round"/>
      </svg>
    </div>
    <div>
      <h1>Clawdmentine</h1>
      <div class="st"><span class="dot" id="dot"></span><span id="status">Connecting...</span></div>
    </div>
  </div>
  <span class="pill" id="pill">Connecting</span>
</header>

<section id="wifi">
  <div class="sh"><h2>WiFi</h2><svg class="ic tl" viewBox="0 0 24 24" aria-hidden="true"><path d="M5 12.6a10 10 0 0 1 14 0M8.5 16.1a5 5 0 0 1 7 0M12 19.5h.01M2 9a15 15 0 0 1 20 0"/></svg></div>
  <p class="soft" id="wifinow"></p>
  <div class="fld"><label for="ssid">Network (2.4 GHz)</label><input id="ssid" list="nets" autocomplete="off" autocapitalize="none"><datalist id="nets"></datalist></div>
  <div class="chips" id="netlist"></div>
  <p class="soft" id="scanmsg" role="status" hidden></p>
  <button id="rescan" type="button">Search again</button>
  <div class="fld"><label for="pass">Password</label><input id="pass" type="password" autocomplete="off" autocapitalize="none" spellcheck="false"></div>
  <label class="chk"><input type="checkbox" id="showpw"> Show password</label>
  <label class="chk"><input type="checkbox" id="nopw"> This network has no password</label>
  <button class="main" id="join" type="button">Save and connect</button>
</section>

<div id="rest" style="display:flex;flex-direction:column;gap:16px">
<section id="use">
  <div class="sh"><h2>Usage</h2><svg class="ic or" viewBox="0 0 24 24" aria-hidden="true"><circle cx="12" cy="12" r="9"/><path d="M12 3v9l6.5 3.5"/></svg></div>
  <p class="soft" id="nousage">Shows up after Claude's first reply once your computer is linked. It works in the Claude desktop app and in the terminal, on a paid plan such as Pro or Max.</p>
  <div class="uwrap" id="usage" hidden>
    <div class="urow"><div class="umeta"><span>5 hours</span><b id="u5"></b></div><div class="bar"><i id="b5"></i></div></div>
    <div class="urow"><div class="umeta"><span>Week</span><b id="u7"></b></div><div class="bar wk"><i id="b7"></i></div></div>
    <div class="urow" id="chat" hidden><div class="umeta"><span>This chat</span><b id="uc"></b></div><div class="bar"><i id="bc"></i></div></div>
    <p class="soft">On the face, the left edge shows the 5-hour limit and the right edge the week.</p>
  </div>
</section>

<section>
  <div class="sh"><h2>Screen</h2><svg class="ic" viewBox="0 0 24 24" aria-hidden="true"><rect x="3" y="4" width="18" height="14" rx="3"/><path d="M8 21h8M12 18v3"/></svg></div>
  <div class="g2" id="screens"></div>
</section>

<section>
  <div class="sh"><h2>Moods</h2><svg class="ic" viewBox="0 0 24 24" aria-hidden="true"><circle cx="12" cy="12" r="9"/><path d="M8.5 14.5a4 4 0 0 0 7 0M9 10h.01M15 10h.01"/></svg></div>
  <div class="g3" id="moods"></div>
  <div class="sep">
    <label for="say">Say something</label>
    <div class="row"><input id="say" type="text" maxlength="80" placeholder="Coffee break in 5?"><button id="saybtn" type="button">Say</button></div>
  </div>
</section>

<section id="weather">
  <div class="sh"><h2>Weather</h2><svg class="ic or" viewBox="0 0 24 24" aria-hidden="true"><circle cx="8.5" cy="8.5" r="3.5"/><path d="M8.5 1.8v1M1.8 8.5h1M3.8 3.8l.7.7M13.2 3.8l-.7.7M10 20h7.5a3.5 3.5 0 0 0 .4-7 5 5 0 0 0-9.4 1.2A3 3 0 0 0 10 20z"/></svg></div>
  <div class="fline"><span id="citynow" class="soft"></span><b id="temp" class="num"></b></div>
  <div class="fld"><label for="city">Your city</label><div class="row"><input id="city" type="text" autocomplete="off" placeholder="City name"><button id="findcity" type="button">Search</button></div></div>
  <div class="list" id="cities"></div>
  <div class="fline"><label class="chk"><input type="checkbox" id="fahr"> Fahrenheit</label><button id="nocity" type="button">Turn off</button></div>
  <p class="soft">When nothing is happening, the face glides to the time and weather now and then. For this, the name you search for and the rough position of your city go to <a href="https://open-meteo.com/">Open-Meteo.com</a>, a free weather service (CC BY 4.0). Place names come from GeoNames.</p>
</section>

<section id="link">
  <div class="sh"><h2>Link Claude Code</h2><svg class="ic" viewBox="0 0 24 24" aria-hidden="true"><path d="M4 17l6-6-6-6M12 19h8"/></svg></div>
  <div class="note good" id="linkok" role="status" hidden><b id="okhead"></b><span id="oktext"></span></div>
  <p class="soft" id="macnote" hidden>On a Mac, you may be asked if Claude can find devices on your local network. Click <b>Allow</b>, because Clawdmentine is one. Does he not react? Open System Settings, Privacy &amp; Security, Local Network, turn on Claude, then quit Claude and open it again.</p>
  <p class="note" id="oldnote" hidden>Do you use several Claude sessions at once? Link this computer once more, so he can tell them apart.</p>
  <button id="again" type="button" hidden>Link another computer</button>
  <div class="note" id="onpc" hidden><span>Open this address on the computer where you use Claude Code:</span><span class="addr" id="pcaddr"></span></div>
  <div class="uwrap" id="steps">
  <p>Do this on the computer where you use Claude Code.</p>
  <div class="g2"><button id="win" type="button">Windows</button><button id="mac" type="button">Mac or Linux</button></div>
  <ol><li>Click <b>Copy</b>.</li><li><span id="open"></span></li><li id="paste"></li></ol>
  <textarea id="cfg" readonly spellcheck="false" aria-label="Line to copy"></textarea>
  <button class="main" id="copy" type="button"><svg class="ic" style="width:16px;height:16px;color:currentColor" viewBox="0 0 24 24" aria-hidden="true"><rect x="9" y="9" width="11" height="11" rx="2"/><path d="M5 15H4a2 2 0 0 1-2-2V4a2 2 0 0 1 2-2h9a2 2 0 0 1 2 2v1"/></svg><span id="copylbl">Copy</span></button>
  <p class="soft" id="pastenote"></p>
  <p class="soft">This page tells you when it worked. The line keeps your other settings and saves a backup.</p>
  </div>
  <p class="soft">What is sent, to Clawdmentine's address and without encryption: the kind of each step (such as "reading" or "done"), a random number for each chat, and how much of your usage limits and of the current chat is used. Your prompts, code, file names and login are not sent. A linked laptop also sends this on other networks, such as in a café, where it normally reaches nobody.</p>
  <p class="soft" id="unlink">To unlink this computer later, run <code id="rm"></code></p>
</section>

<section id="cloud">
  <div class="sh"><h2>Cloud work</h2><svg class="ic tl" viewBox="0 0 24 24" aria-hidden="true"><path d="M7 18.5h10a4 4 0 0 0 .6-8A6 6 0 0 0 6.2 9.2 4.7 4.7 0 0 0 7 18.5z"/></svg></div>
  <p class="soft">Optional. With your own free mailbox, he also reacts when Claude works in the cloud, such as in projects. <a href="https://github.com/Kjubikstronk/clawdmentine/tree/main/mailbox">How to get one</a></p>
  <div class="fline"><span id="mailnow" class="soft"></span><button id="nomail" type="button">Turn off</button></div>
  <div class="fld"><label for="mail">The line under "2. For Clawdmentine" on your mailbox page</label><div class="row"><input id="mail" type="text" autocomplete="off" autocapitalize="none" spellcheck="false" placeholder="...workers.dev#..."><button id="savemail" type="button">Save</button></div></div>
  <p class="note" id="mailerr" role="alert" hidden></p>
  <p class="soft">He asks the mailbox every few seconds. The answer is one word such as "working", sent without encryption. Your prompts and code are never in it.</p>
</section>

<section>
  <div class="sh"><h2>Settings</h2><svg class="ic" viewBox="0 0 24 24" aria-hidden="true"><path d="M4 6h16M4 12h16M4 18h16"/><circle cx="9" cy="6" r="2" fill="var(--card)"/><circle cx="15" cy="12" r="2" fill="var(--card)"/><circle cx="10" cy="18" r="2" fill="var(--card)"/></svg></div>
  <div class="fld"><label for="rot">Rotate picture</label><select id="rot"><option value="0">Normal</option><option value="1">Quarter turn</option><option value="2">Upside down</option><option value="3">Three quarter turn</option></select></div>
  <div class="sep" id="center"><b>Center him</b>
  <p class="soft">Does his screen sit a little crooked in the case? Move these until the cross on his screen is level and the ring has the same gap all around. The lines go away by themselves.</p>
  <div class="fld"><div class="fline"><label for="tilt">Tilt</label><span class="mono num soft" id="tiltv"></span></div><input id="tilt" type="range" min="-10" max="10" step="0.5"></div>
  <div class="fld"><div class="fline"><label for="right">Left or right</label><span class="mono num soft" id="rightv"></span></div><input id="right" type="range" min="-8" max="8"></div>
  <div class="fld"><div class="fline"><label for="down">Up or down</label><span class="mono num soft" id="downv"></span></div><input id="down" type="range" min="-8" max="8"></div>
  <div class="g2"><button id="lines" type="button">Show the lines</button><button id="recenter" type="button">Back to zero</button></div></div>
  <div class="fld"><div class="fline"><label for="bright">Brightness <span class="soft">(if BL pin is wired)</span></label><span class="mono num soft" id="bval">255</span></div><input id="bright" type="range" min="5" max="255"></div>
  <div class="sep"><label class="chk"><input type="checkbox" id="fast"> Faster display</label>
  <p class="soft">Makes him move more smoothly. Leave it off with loose jumper wires. If you see coloured dots or stripes, switch it off again.</p></div>
  <div class="sep"><label class="chk"><input type="checkbox" id="night"> Quiet hours at night</label>
  <div class="g2" id="hours"><div class="fld"><label for="nfrom">From</label><input id="nfrom" type="time"></div><div class="fld"><label for="nto">To</label><input id="nto" type="time"></div></div>
  <p class="soft">He gets dim, darker still while he sleeps, and leaves out the clock and weather. "Needs you!" and Claude's work still show. The BOOT button brightens him for 10 seconds.</p></div>
  <div class="fld"><label for="tz">Time zone</label><select id="tz"></select></div>
</section>

<section id="upd">
  <div class="sh"><h2>Update</h2><svg class="ic tl" viewBox="0 0 24 24" aria-hidden="true"><path d="M12 4v11M7.5 10.5L12 15l4.5-4.5M4 20h16"/></svg></div>
  <div class="fline"><span class="soft">Installed version</span><b id="ver" class="mono num"></b></div>
  <div class="fline" id="heat" hidden><span class="soft">Chip temperature</span><b id="chip" class="num"></b></div>
  <p class="soft">Download the new <a href="https://github.com/Kjubikstronk/clawdmentine/tree/main/firmware">clawdmentine.bin</a> and pick it here. WiFi, settings and the link to your computer stay.</p>
  <input id="file" type="file" accept=".bin" aria-label="Update file">
  <button class="main" id="update" type="button">Update</button>
  <p id="upmsg" role="status" hidden></p>
  <div class="row" id="codebox" hidden><input id="code" type="text" inputmode="numeric" maxlength="6" autocomplete="off" aria-label="Code from Clawdmentine's screen" placeholder="6 digits"><button id="codeok" type="button">OK</button></div>
  <div class="bar" id="upbar" hidden><i></i></div>
</section>

<section id="gift">
  <div class="sh"><h2>Pack as a gift</h2><svg class="ic or" viewBox="0 0 24 24" aria-hidden="true"><path d="M4 11h16v9H4zM3 7h18v4H3zM12 7v13M12 7c-1-4-6-4-6-1.5S9 7 12 7c3 0 6 0 6-1.5S13 3 12 7z"/></svg></div>
  <p class="soft">For when you give him away. He forgets everything about you and makes his big entrance when he is plugged in at his new home. Then he shows the code to set up the WiFi there.</p>
  <button id="entrance" type="button">Watch his entrance</button>
  <button id="pack" type="button">Pack him</button>
  <div class="note" id="packask" role="alert" hidden><b>Pack him now?</b><span>This deletes your WiFi and its password, the link to your computer, your mailbox line, your city and your settings from him. It can't be undone.</span>
  <span id="packrm" hidden>Does a computer still send to him? Run this line on it first: <code id="rm2"></code> Skip this if you linked that computer to another Clawdmentine afterwards, because the line unlinks that one too.</span>
  <div class="g2"><button id="packno" type="button">Cancel</button><button id="packyes" class="main" type="button">Yes, pack him</button></div></div>
</section>
</div>
<div id="msg" role="status"></div>
</main><script>
const $=i=>document.getElementById(i);let S={},first=true,os=/Mac|Linux|X11/.test(navigator.userAgent)&&!/Android/.test(navigator.userAgent)?'mac':'win';
function toast(t){$('msg').textContent=t;$('msg').style.opacity=1;clearTimeout(toast.t);toast.t=setTimeout(()=>$('msg').style.opacity=0,2500)}
async function get(u){try{const r=await fetch(u);if(!r.ok)throw 0;return r}catch(e){toast('Clawdmentine did not answer')}}
async function post(u,d,no=toast){try{const r=await fetch(u,{method:'POST',headers:{'X-Clawdmentine':'1'},body:new URLSearchParams(d)});if(!r.ok){no(await r.text());return}return r}catch(e){no('Clawdmentine did not answer')}}
function btn(box,label,fn){const b=document.createElement('button');b.type='button';b.textContent=label;b.onclick=fn;$(box).append(b);return b}
const scr=['Face','Usage','Clock','Address'].map((n,i)=>btn('screens',n,async()=>{await get('/api/screen?s='+i);load()}));
const moodBtns='happy love wink smug squish surprised thinking focused alert sad angry dizzy sleepy drowsy fireworks'.split(' ').map(m=>btn('moods',m[0].toUpperCase()+m.slice(1),async function(){moodBtns.forEach(x=>x.className='');this.className='on';clearTimeout(moodBtns.t);moodBtns.t=setTimeout(()=>this.className='',m=='fireworks'?30000:5000);await get('/api/mood?m='+m)}));
const TZ=[['Central Europe (Berlin, Belgrade, Paris)','CET-1CEST,M3.5.0,M10.5.0/3','Europe/(Berlin|Belgrade|Paris|Vienna|Zurich|Rome|Madrid|Amsterdam|Brussels|Prague|Warsaw|Budapest|Zagreb|Ljubljana|Sarajevo|Skopje|Podgorica|Copenhagen|Oslo|Stockholm|Bratislava|Luxembourg|Tirane|Malta)|Arctic'],['UK, Ireland, Portugal','GMT0BST,M3.5.0/1,M10.5.0','Europe/(London|Dublin|Lisbon)'],['Eastern Europe (Athens, Helsinki)','EET-2EEST,M3.5.0/3,M10.5.0/4','Europe/(Athens|Helsinki|Bucharest|Sofia|Riga|Tallinn|Vilnius|Kyiv|Kiev)'],['Istanbul','<+03>-3','Istanbul'],['Dubai','<+04>-4','Dubai'],['India','IST-5:30','Kolkata|Calcutta'],['China, Singapore','CST-8','Shanghai|Singapore|Hong_Kong|Taipei|Perth|Manila'],['Japan, Korea','JST-9','Tokyo|Seoul'],['Sydney','AEST-10AEDT,M10.1.0,M4.1.0/3','Sydney|Melbourne|Hobart|Canberra'],['New Zealand','NZST-12NZDT,M9.5.0,M4.1.0/3','Auckland'],['UTC','UTC0','UTC'],['Brazil (Sao Paulo)','<-03>3','Sao_Paulo'],['US Eastern','EST5EDT,M3.2.0,M11.1.0','New_York|Toronto|Detroit'],['US Central','CST6CDT,M3.2.0,M11.1.0','Chicago|Winnipeg'],['US Mountain','MST7MDT,M3.2.0,M11.1.0','Denver|Edmonton|Boise'],['US Pacific','PST8PDT,M3.2.0,M11.1.0','Los_Angeles|Vancouver|Tijuana']];
for(const z of TZ)$('tz').add(new Option(z[0],z[1]));
function left(t){let s=Math.max(60,t-Date.now()/1000),d=Math.floor(s/86400),h=Math.floor(s/3600%24),m=Math.floor(s/60%60);return d?d+'d '+h+'h':h?h+'h '+m+'m':m+'m'}
const phone=/Android|iPhone|iPad|iPod/.test(navigator.userAgent)||/Macintosh/.test(navigator.userAgent)&&navigator.maxTouchPoints>1;let more=false,wasNew=false;
function config(){const w=os=='win',u='http://'+location.host+'/link.'+(w?'ps1':'sh');
$('win').className=w?'on':'';$('mac').className=w?'':'on';$('win').ariaPressed=w;$('mac').ariaPressed=!w;
$('pcaddr').textContent='http://'+location.host;
$('open').textContent=w?'Press the Windows key, type powershell and press Enter.':'Press \u2318 Space, type terminal and press Enter. On Linux, open your terminal.';
$('paste').textContent=w?'Press Ctrl V to paste, then press Enter.':'Press \u2318 V to paste, then press Enter. On Linux, use Ctrl Shift V.';
$('pastenote').hidden=w;$('pastenote').textContent='Did your Mac block the paste? It does that with many copied commands. Check that the line is the one from this page, then choose Paste Anyway.';
$('cfg').value=w?`irm ${u} | iex`:`curl -sS ${u} | sh`;$('rm').textContent=$('rm2').textContent=w?`irm "${u}?remove=1" | iex`:`curl -sS "${u}?remove=1" | sh`;linkView()}
// Three states: not linked, linked but nothing heard yet, and working.
function linkView(){const on=S.newLink||S.linked&&!S.moved,mac=os=='mac';if(S.newLink){more=false;wasNew=true}
$('linkok').hidden=!on;$('okhead').textContent=S.newLink?'Linked! One step left.':wasNew?'It works! He heard Claude.':'This Clawdmentine is linked.';
$('oktext').textContent=S.newLink?'Start a new session on that computer and say hi to Claude. In the Claude desktop app, open the Code tab, choose Local and pick a folder. Waiting for the first message...':'He hears Claude from your computer. He reacts to every local session you start there, but not to cloud sessions. For those, see Cloud work.';
$('macnote').hidden=!(S.newLink&&(mac||phone));$('again').hidden=!on||phone||more||S.newLink;$('again').textContent=S.oldLink?'Link again':'Link another computer';$('oldnote').hidden=!S.oldLink||S.newLink;
$('onpc').hidden=!phone||S.newLink;$('steps').hidden=phone||on&&!more;$('unlink').hidden=phone||!on}
$('again').onclick=()=>{more=true;linkView();$('win').focus()};
$('win').onclick=()=>{os='win';config()};$('mac').onclick=()=>{os='mac';config()};
$('copy').onclick=async()=>{const t=$('cfg');t.focus();t.select();let ok=false;try{ok=document.execCommand('copy')}catch(e){}
if(!ok)try{await navigator.clipboard.writeText(t.value);ok=true}catch(e){}
if(ok){$('copylbl').textContent='Copied';setTimeout(()=>$('copylbl').textContent='Copy',1600);toast('Copied')}
else{t.focus();t.select();toast('Press '+(/Mac/.test(navigator.userAgent)?'\u2318 C':'Ctrl C')+' to copy')}};
let saved=false,busy=false;
async function load(){if(saved||busy)return;const r=await get('/api/state');if(!r){$('status').textContent='Not reachable right now';$('pill').textContent='Offline';$('pill').className='pill warn';$('dot').style.background='var(--red)';return}S=await r.json();
$('status').textContent=S.setup?'Setup mode: pick your home WiFi below':S.silent?'No news from Claude for '+S.silent+' min':S.waiting&&S.status!='needs-you'&&(S.status=='idle'||S.status=='sleeping')?'Claude still waits for you':'Claude is '+({'needs-you':'waiting for you',idle:'idle',done:'done',error:'stuck on an error',tidying:'tidying up a long chat',sleeping:'away, Clawdmentine is asleep'}[S.status]||S.status);
$('pill').textContent=S.setup?'Setup Mode':S.status=='needs-you'?'Needs you!':'WiFi Ready';
$('pill').className='pill'+(S.setup||S.status=='needs-you'?' warn':'');
$('dot').style.background=S.setup||S.status=='needs-you'?'var(--amber)':S.status=='done'?'var(--green)':S.status=='error'?'var(--red)':S.status=='idle'?'var(--teal)':'var(--or2)';
$('rest').hidden=S.setup;linkView();if(S.moved)$('status').textContent='My address changed. Please link your computer again below.';
$('wifinow').textContent=S.setup?(S.failed?'Couldn\'t connect to '+S.ssid+'. Check that this 2.4 GHz network is nearby and that the password is correct, then try again.':'Clawdmentine joins this network, then restarts.'):'Connected to '+S.ssid+' at '+S.ip+' ('+S.host+')';
scr.forEach((b,i)=>b.className=i==S.screen?'on':'');
$('ver').textContent=S.version;$('heat').hidden=S.chip==null;$('chip').textContent=(S.fahrenheit?Math.round(S.chip*1.8+32)+' °F':S.chip+' °C')+(S.hot?', too warm. He moves less until he has cooled down.':'');$('citynow').textContent=S.city||'No city yet, so only the time and date show.';$('temp').textContent=!S.city?'':S.temp==null?'waiting...':Math.round(S.temp)+'°';$('nocity').hidden=!S.city;
$('mailnow').textContent=!S.mailbox?'Off':S.mail=='ok'?'Connected to '+S.mailbox:S.mail=='waiting'?'Asking '+S.mailbox+'...':'Not working yet: '+S.mail+(S.mail=='wrong key'?'. Copy the line under "2. For Clawdmentine" again, capitals matter.':'');$('nomail').hidden=!S.mailbox;
$('chat').hidden=S.context==null;if(S.context!=null){$('uc').textContent=Math.round(S.context)+'% full';$('bc').style.width=S.context+'%';$('bc').style.background=S.context>=85?'var(--amber)':'var(--or2)'}
const has=S.five!=null||S.week!=null;$('usage').hidden=!has&&S.context==null;$('nousage').hidden=has;
for(const[k,v,t]of[['5',S.five,S.fiveReset],['7',S.week,S.weekReset]]){$('u'+k).textContent=v==null?'unknown':Math.round(v)+'%'+(t?', resets in '+left(t):'');const el=$('b'+k);el.style.width=Math.min(100,v||0)+'%';el.style.background=v>=90?'var(--red)':v>=75?'var(--amber)':k=='7'?'var(--teal)':'var(--or2)'}
if(first){first=false;if(!S.setup){$('rest').after($('wifi'));if(!S.linked||S.moved||S.newLink)$('rest').prepend($('link'))}
if(!S.tzChosen){const h=Intl.DateTimeFormat().resolvedOptions().timeZone,z=TZ.find(z=>new RegExp(z[2]).test(h));if(z){S.tz=z[1];post('/api/settings',{tz:z[1]})}}
$('fahr').checked=S.fahrenheit;$('ssid').value=S.ssid;$('fast').checked=S.fast;$('night').checked=S.night;$('hours').hidden=!S.night;$('nfrom').value=S.nightFrom;$('nto').value=S.nightTo;$('rot').value=S.rotation;for(const i of dials)$(i).value=S[i]||0;dialText();$('bright').value=S.brightness;$('bval').textContent=S.brightness;
if(![...$('tz').options].some(o=>o.value==S.tz))$('tz').add(new Option('Custom: '+S.tz,S.tz));$('tz').value=S.tz;
if(S.setup)scan()}}
const scanSay=t=>{$('scanmsg').textContent=t;$('scanmsg').hidden=!t};
async function scan(n){n=n||0;if(!n){if($('rescan').disabled)return;$('rescan').disabled=true;$('netlist').textContent='';scanSay('Looking for WiFi...')}
let d;try{d=await(await fetch('/api/scan')).json()}catch(e){}
if(d&&d.busy&&n<12)return setTimeout(()=>scan(n+1),1500);
$('rescan').disabled=false;const found=d&&d.networks?[...new Set(d.networks.map(n=>n.ssid).filter(Boolean))]:[];
scanSay(!d||d.busy?'The search did not work. Please search again.':found.length?'':'Nothing found. Move closer to your router and search again.');found.forEach(n=>btn('netlist',n,()=>{$('ssid').value=n;$('pass').focus()}))}
$('join').onclick=async()=>{const n=$('ssid').value,p=$('nopw').checked?'':$('pass').value;
if(!n)return toast('Pick a network first');if(!p&&!$('nopw').checked)return toast('Type the WiFi password');
if(!await post('/api/wifi',{ssid:n,pass:p}))return;
saved=true;$('rest').hidden=true;$('status').textContent='Saved';$('pill').textContent='Restarting';$('pill').className='pill warn';
const w=$('wifi');w.textContent='';
const h=document.createElement('h2');h.textContent='Next steps';const o=document.createElement('ol');
for(const t of['Clawdmentine is restarting and joining '+n+'.','Connect this device to '+n+' again too.','Clawdmentine shows its address on its screen. Open that address in the browser on the computer where you use Claude Code.','If the QR code comes back instead, it couldn\'t connect. Check that the 2.4 GHz network is nearby and that the password is correct, then scan the code to try again.']){const l=document.createElement('li');l.textContent=t;o.append(l)}
w.append(h,o)};
$('rescan').onclick=()=>scan();
$('showpw').onchange=()=>$('pass').type=$('showpw').checked?'text':'password';
$('saybtn').onclick=()=>{const t=$('say').value.trim();if(t)post('/api/say',{t})};$('say').onkeydown=e=>{if(e.key=='Enter')$('saybtn').click()};
const dials=['tilt','right','down'],dialText=()=>{const[t,r,d]=dials.map(i=>+$(i).value);$('tiltv').textContent=t+'\u00b0';$('rightv').textContent=r?Math.abs(r)+(r<0?' left':' right'):'0';$('downv').textContent=d?Math.abs(d)+(d<0?' up':' down'):'0'};
// Sends while a slider moves, one request at a time, and saves when it is let go.
let dialBusy=false,dialNext=null;
async function dial(live){dialText();dialNext={live:live&&!(dialNext&&!dialNext.live)};if(dialBusy)return;dialBusy=true;
while(dialNext){const d=Object.fromEntries(dials.map(i=>[i,$(i).value]));if(dialNext.live)d.live=1;dialNext=null;await post('/api/settings',d)}dialBusy=false}
for(const i of dials){$(i).oninput=()=>dial(true);$(i).onchange=()=>dial(false)}
$('lines').onclick=()=>dial(false);$('recenter').onclick=()=>{for(const i of dials)$(i).value=0;dial(false)};
$('bright').oninput=()=>$('bval').textContent=$('bright').value;
for(const[i,k]of[['rot','rotation'],['bright','brightness'],['tz','tz']])$(i).onchange=()=>post('/api/settings',{[k]:$(i).value});
$('fast').onchange=()=>post('/api/settings',{fast:$('fast').checked?1:0});$('night').onchange=()=>{const n=$('night').checked;$('hours').hidden=!n;post('/api/settings',{night:n?1:0})};for(const[i,k]of[['nfrom','nightFrom'],['nto','nightTo']])$(i).onchange=()=>{if($(i).value)post('/api/settings',{[k]:$(i).value})};
$('findcity').onclick=async()=>{const n=$('city').value.trim();if(n.length<2)return toast('Type a city first');$('cities').textContent='';
try{const r=await(await fetch('https://geocoding-api.open-meteo.com/v1/search?count=6&language=en&name='+encodeURIComponent(n))).json();
if(!r.results)return toast('No city with that name');
for(const c of r.results){const full=[c.name,c.admin1,c.country].filter((x,i,a)=>x&&a.indexOf(x)==i).join(', ');btn('cities',full,async()=>{
if(await post('/api/settings',{city:c.name.slice(0,30),lat:c.latitude.toFixed(1),lon:c.longitude.toFixed(1)})){$('cities').textContent='';$('city').value='';toast('Saved');load();setTimeout(load,3000)}})}
}catch(e){toast('The city search did not answer. Is this device online?')}};
$('city').onkeydown=e=>{if(e.key=='Enter')$('findcity').click()};$('mail').onkeydown=e=>{if(e.key=='Enter')$('savemail').click()};$('savemail').onclick=async()=>{let v=$('mail').value.trim();if(!v.includes('CLAWDMENTINE_MAILBOX'))v=v.replace(/\s/g,'');const no=t=>{$('mailerr').textContent=t+'.';$('mailerr').hidden=false};$('mailerr').hidden=true;if(!v){no('Paste the line first');return}const k=v.match(/#([\w-]*)/);if(k&&k[1].length!=32&&!v.includes('CLAWDMENTINE_MAILBOX')){no('The part after the # has '+k[1].length+' characters, but it should have 32. Please copy all of it');return}if(await post('/api/settings',{mailbox:v},no)){$('mail').value='';toast('Saved')}load()};$('nomail').onclick=async()=>{$('mailerr').hidden=true;await post('/api/settings',{mailbox:''});load()};
$('nocity').onclick=async()=>{await post('/api/settings',{city:''});load()};
$('fahr').onchange=()=>post('/api/settings',{fahrenheit:$('fahr').checked?1:0});
const wait=t=>new Promise(r=>setTimeout(r,t)),up=t=>{$('upmsg').textContent=t;$('upmsg').hidden=!t};
$('update').onclick=async()=>{const f=$('file').files[0];if(!f)return toast('Pick the file first');if(busy)return;
if(f.size<200000||f.size>2100000)return up('That is not a Clawdmentine file.');
if(!await post('/api/update/ask',{}))return;busy=true;let code;
try{up('Clawdmentine shows a code now. Type it here:');$('code').value='';$('codebox').hidden=false;$('code').focus();
for(const end=Date.now()+118000;;){code=await new Promise(ok=>{$('codeok').onclick=()=>ok($('code').value.trim());setTimeout(()=>ok(''),Math.max(0,end-Date.now()))});
if(Date.now()>=end)throw'That took too long, so nothing was changed.';if(!/^\d{6}$/.test(code)){up('Type the 6 digits from his screen:');continue}
const r=await fetch('/api/update/code',{method:'POST',headers:{'X-Clawdmentine':'1'},body:new URLSearchParams({code})});if(r.ok)break;
const t=await r.text();if(r.status!=403)throw t+'.';up(t+':');$('code').value='';$('code').focus()}
$('codebox').hidden=true;
up('Updating. Please keep it plugged in.');$('upbar').hidden=false;
await new Promise((ok,no)=>{const x=new XMLHttpRequest;x.open('POST','/api/update');x.setRequestHeader('X-Clawdmentine','1');x.setRequestHeader('X-Clawdmentine-Code',code);x.setRequestHeader('Content-Type','application/octet-stream');
x.upload.onprogress=e=>$('upbar').firstChild.style.width=e.loaded/e.total*100+'%';x.onload=()=>x.status==200?ok():no(x.responseText);x.onerror=()=>no('The connection broke, so nothing was changed. Please try again.');x.send(f)});
up('Done! Clawdmentine is starting again.');await wait(6000);
for(let i=0;i<30;i++){try{const c=new AbortController;setTimeout(()=>c.abort(),2000);const n=await(await fetch('/api/state',{signal:c.signal})).json();up('Clawdmentine is back with version '+n.version+'.');break}catch(e){await wait(1500)}}
}catch(e){up(typeof e=='string'?e:'Clawdmentine did not answer. Please try again.')}
$('codebox').hidden=$('upbar').hidden=true;busy=false;load()};
$('code').onkeydown=e=>{if(e.key=='Enter')$('codeok').click()};
$('entrance').onclick=()=>get('/api/mood?m=entrance');
const ask=on=>{$('packask').hidden=!on;$('packrm').hidden=!S.linked;$('pack').hidden=on;$(on?'packno':'pack').focus()};$('pack').onclick=()=>ask(true);$('packno').onclick=()=>ask(false);
$('packyes').onclick=async()=>{if(busy||!await post('/api/gift',{}))return;saved=true;$('wifi').hidden=true;$('status').textContent='Packing';$('pill').textContent='Goodbye!';
const g=$('gift');for(const e of[...$('rest').children])e.hidden=e!=g;g.textContent='';const h=document.createElement('h2');h.textContent='Almost packed';const o=document.createElement('ol');
for(const t of['Wait until his screen says "All packed!".','Pull the plug, and put him in his box.','He is new again now. His big entrance plays only once, so it is best not to plug him in again before the next person does.']){const l=document.createElement('li');l.textContent=t;o.append(l)}
g.append(h,o);scrollTo(0,0)};
config();load();setInterval(()=>{if(!document.hidden)load()},4000);
</script></body></html>
)HTML";
