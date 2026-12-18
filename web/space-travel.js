/*
 * space-travel.js - runs Space Travel (1969) in the browser.
 *
 * The game itself is the C translation compiled to WebAssembly
 * (space-travel.wasm); this file only feeds it the pushbuttons, keeps the
 * PDP-7's pace and draws the Graphic-II display list on a canvas.
 *
 * The page needs <canvas id="st-screen">; buttons with data-pb="k" act as
 * pushbutton k, and optional elements #st-speed and #st-restart.
 *
 * Copyright (C) 2026 the space-travel authors.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
(function () {
  "use strict";

  const canvas = document.getElementById("st-screen");
  if (!canvas) return;
  const ctx = canvas.getContext("2d");
  const wasmUrl = canvas.dataset.wasm || "space-travel.wasm";

  /* One PDP-7 memory cycle took 1.75 microseconds; the port counts about
   * 10% fewer cycles than the original executes. */
  const MS_PER_CYCLE = (1.75 * 1.10) / 1000;
  const PB = (k) => 0o400000 >>> k;

  let ex = null;
  let pristine = null;
  let speed = 1;
  let next = 0;
  const held = new Set();      /* buttons held down now */
  const tapped = new Set();    /* pressed since the last frame */

  /* keys follow what moves on the screen: up moves the ship up (pushbutton 3),
   * left turns the view left (pushbutton 5) */
  const KEYS = {
    ArrowLeft: 5, ArrowRight: 4, ArrowDown: 2, ArrowUp: 3,
    a: 5, d: 4, s: 2, w: 3,
    "+": 7, "=": 7, z: 7, "-": 6, _: 6, x: 6,
    n: 1, Enter: 1,
    0: 0, 1: 1, 2: 2, 3: 3, 4: 4, 5: 5, 6: 6, 7: 7,
  };

  function down(k) { held.add(k); tapped.add(k); }
  function up(k) { held.delete(k); }

  function buttons() {
    let b = 0;
    for (const k of held) b |= PB(k);
    for (const k of tapped) b |= PB(k);
    tapped.clear();
    return b;
  }

  /* Reload the program, as the operator did after a quit or a core dump. */
  function restart() {
    new Uint8Array(ex.memory.buffer).set(pristine);
    ex.web_start();
    next = performance.now();
  }

  function setSpeed(s) {
    speed = s;
    const el = document.getElementById("st-speed");
    if (el) el.textContent = "Speed " + speed + "x";
  }

  /* ---- drawing: a vector screen with a slow-fading phosphor ---- */

  let size = 0, scale = 1;

  function resize() {
    const css = canvas.getBoundingClientRect().width;
    const px = Math.max(256, Math.round(css * (window.devicePixelRatio || 1)));
    if (px !== size) {
      size = px;
      canvas.width = canvas.height = px;
      scale = px / 1024;
      ctx.fillStyle = "#000";
      ctx.fillRect(0, 0, px, px);
    }
  }

  const LEVEL = [0.42, 0.58, 0.78, 1.0];   /* the four intensities */

  function draw(now) {
    resize();
    ctx.globalCompositeOperation = "source-over";
    ctx.fillStyle = "rgba(0, 0, 0, 0.34)";   /* afterglow */
    ctx.fillRect(0, 0, size, size);
    const n = ex.web_render(Math.floor(now / 450) & 1);
    const items = new Int32Array(ex.memory.buffer, ex.web_items(), n * 5);
    ctx.globalCompositeOperation = "lighter";
    ctx.lineCap = "round";
    ctx.lineWidth = Math.max(1, 1.6 * scale);
    ctx.shadowColor = "rgba(120, 255, 170, 0.9)";
    ctx.shadowBlur = 5 * scale;
    for (let level = 0; level < 4; level++) {
      ctx.strokeStyle = ctx.fillStyle = "rgba(190, 255, 215, " + LEVEL[level] + ")";
      ctx.beginPath();
      for (let i = 0; i < n; i++) {
        const p = i * 5;
        if (items[p + 4] !== level) continue;
        const x0 = items[p] * scale, y0 = (1023 - items[p + 1]) * scale;
        if (items[p + 2] < 0) {
          ctx.moveTo(x0 + 1.4 * scale, y0);
          ctx.arc(x0, y0, 1.4 * scale, 0, 2 * Math.PI);
        } else {
          ctx.moveTo(x0, y0);
          ctx.lineTo(items[p + 2] * scale, (1023 - items[p + 3]) * scale);
        }
      }
      ctx.stroke();
      ctx.fill();
    }
    ctx.shadowBlur = 0;
  }

  /* ---- the main loop ---- */

  function tick(now) {
    let frames = 0;
    while (now >= next && frames < 8) {
      const c = ex.web_frame(buttons());
      if (c === 0) { restart(); break; }
      next += c * MS_PER_CYCLE / speed;
      frames++;
    }
    if (now - next > 1000) next = now;   /* the tab was in the background */
    draw(now);
    requestAnimationFrame(tick);
  }

  /* ---- input ---- */

  window.addEventListener("keydown", (e) => {
    if (e.metaKey || e.ctrlKey || e.altKey) return;
    const k = KEYS[e.key.length === 1 ? e.key.toLowerCase() : e.key];
    if (k === undefined) return;
    if (e.target && /input|textarea|select/i.test(e.target.tagName)) return;
    e.preventDefault();
    if (!e.repeat) down(k);
  });
  window.addEventListener("keyup", (e) => {
    const k = KEYS[e.key.length === 1 ? e.key.toLowerCase() : e.key];
    if (k !== undefined) up(k);
  });
  window.addEventListener("blur", () => held.clear());

  for (const el of document.querySelectorAll("[data-pb]")) {
    const k = Number(el.dataset.pb);
    el.addEventListener("pointerdown", (e) => { e.preventDefault(); el.setPointerCapture(e.pointerId); down(k); });
    for (const t of ["pointerup", "pointercancel", "lostpointercapture"])
      el.addEventListener(t, () => up(k));
    el.addEventListener("contextmenu", (e) => e.preventDefault());
  }
  const sp = document.getElementById("st-speed");
  if (sp) sp.addEventListener("click", () => setSpeed(speed >= 8 ? 1 : speed * 2));
  const rs = document.getElementById("st-restart");
  if (rs) rs.addEventListener("click", () => restart());

  /* ---- start ---- */

  fetch(wasmUrl)
    .then((r) => r.arrayBuffer())
    .then((bytes) => WebAssembly.instantiate(bytes, {}))
    .then(({ instance }) => {
      ex = instance.exports;
      pristine = new Uint8Array(ex.memory.buffer).slice();
      setSpeed(1);
      restart();
      requestAnimationFrame(tick);
    })
    .catch((err) => {
      const msg = document.getElementById("st-error");
      if (msg) msg.hidden = false;
      console.error(err);
    });
})();
