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
  /* a bigger screen: the panel's picture keeps the 240 x 240 screen at 20% of its width (about 208 px on the page). Here it is
     enlarged to nearly fill the recess between the knobs and the buttons (25.5%, about 265 px), with a black frame round it and a little room to the buttons */
  const st = document.createElement("style");
  st.textContent = ".device canvas { left: 29.0%; top: 5.7%; width: 25.5%; height: 39.8%; border-radius: 3px; box-shadow: 0 0 0 clamp(5px, 1.1vw, 12px) #0f1114; }";
  document.head.appendChild(st);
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
