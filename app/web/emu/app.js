// SPDX-License-Identifier: MPL-2.0
// Ear Olympics' part of the emulator page: the keyboard shortcuts and the MIDI keyboard, listed under the controls.
export function attach() {
  const head = document.querySelector("header");   // a way from the emulator to the installer, under the title
  if (head && !head.querySelector(".install-link")) {
    const a = document.createElement("a");
    a.className = "install-link";
    a.href = "../install/";
    a.textContent = "Install on your FM-1";
    a.style.cssText = "display:inline-block;margin:.4rem 0 .2rem;padding:.45rem .9rem;border-radius:.5rem;background:#c23a22;color:#fff;font-weight:600;text-decoration:none";
    head.appendChild(a);
  }
  /* a bigger screen: the page keeps the panel at most 1040 px wide, which shows the 240 x 240 screen at about 208 px.
     Three sizes (the choice is remembered): Big 1400 px (screen about 280), Bigger 1700 (about 340), Normal 1040 */
  const sizes = [["Big", 1400], ["Bigger", 1700], ["Normal", 1040]];
  let at = 0;
  try { const k = parseInt(localStorage.getItem("eo_emu_size"), 10); if (k >= 0 && k < sizes.length) at = k; } catch (e) {}
  const st = document.createElement("style");
  document.head.appendChild(st);
  const fit = () => { st.textContent = `main, body > header { max-width: ${sizes[at][1]}px !important; }`; };
  fit();
  if (head && !head.querySelector(".size-link")) {
    const z = document.createElement("button");
    z.type = "button";
    z.className = "size-link";
    const say = () => { z.textContent = `Screen size: ${sizes[at][0]} (click to change)`; };
    say();
    z.style.cssText = "display:inline-block;margin:.4rem .6rem .2rem 0;padding:.45rem .9rem;border-radius:.5rem;border:1px solid #888;background:transparent;color:inherit;font:inherit;cursor:pointer";
    z.addEventListener("click", () => {
      at = (at + 1) % sizes.length;
      try { localStorage.setItem("eo_emu_size", String(at)); } catch (e) {}
      fit();
      say();
    });
    head.appendChild(z);
  }
  const bar = document.querySelector(".bar");
  if (!bar) return;
  const d = document.createElement("details");
  d.className = "speak";
  d.open = true;
  d.innerHTML = `
    <style>.speak table { border-collapse: collapse; margin: .4rem 0; } .speak th { text-align: left; padding: .15rem 1.2rem .15rem 0; white-space: nowrap; vertical-align: top; font-weight: 600; } .speak td { padding: .15rem 0; }</style>
    <summary><h2>Keyboard shortcuts</h2></summary>
    <p>Click the panel once so it has focus, then use these. They can be turned off with the checkbox above.</p>
    <table>
      <tbody>
        <tr><th scope="row">P</th><td>PLAY: picks the game on the game select screen; in a game it starts, plays it again, or moves the talk along</td></tr>
        <tr><th scope="row">Esc</th><td>HOME: back to the game select screen (during the talk it skips instead)</td></tr>
        <tr><th scope="row">Up / Down arrow</th><td>The SELECT knob: on the game select screen it chooses the game; inside a game it does something different in each (in Copycat it picks the root note)</td></tr>
        <tr><th scope="row">Q W E R T Y U I</th><td>The bottom row of keys, the first eight</td></tr>
        <tr><th scope="row">A S D F G H J K</th><td>The bottom row, the next eight</td></tr>
        <tr><th scope="row">1 2 3 4 5 6 7 8 9 0 -</th><td>The top row of keys, all eleven</td></tr>
        <tr><th scope="row">Z / X</th><td>OCT- / OCT+ (the games don't use them)</td></tr>
        <tr><th scope="row">Tab, then arrows</th><td>Move to any knob or button, then turn it with the arrow keys (Page Up and Page Down are faster) or press it with Space.</td></tr>
      </tbody>
    </table>
    <p class="note">The other buttons and knobs (SEL, SAVE, PRESETS, KNOB 1 to 4) can be clicked, or reached with Tab. In Name That Interval, KNOB 1 picks the level on Van's title screen.</p>
    <h2 style="margin-top:1rem">MIDI keyboard</h2>
    <p class="note">Choose your keyboard in the "MIDI in" menu above (the browser asks to allow MIDI the first time). MIDI notes 53 to 79 (F3 to G5) play the 27 keys. Other notes are ignored.</p>`;
  bar.insertAdjacentElement("afterend", d);
}
