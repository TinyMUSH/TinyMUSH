/*
 * Client of TinyMUSH for web browsers. It speaks the protocol of docs/API.md.
 *
 * Players write the texts of the game: they only go in the page with textContent, never as HTML.
 */
"use strict";

(() => {
  const MOST_LINES = 5000;     // Older lines leave the page
  const MOST_HISTORY = 200;
  const PING_TIME = 45000;     // Some networks close a quiet connection
  const RETRY_TIMES = [2000, 4000, 8000, 15000, 30000];
  const SECRET = /^\s*@?(password|newpassword|pcreate|connect|create)\b/i; // Not in the history

  const $ = (id) => document.getElementById(id);
  const output = $("output"), below = $("below"), login = $("login"), typing = $("typing"), line = $("line"), status = $("status");

  /* ---- Settings: only on this computer ---- */

  const settings = {size: 15, theme: "dark", echo: true, reader: false, links: true, panels: true, panelsNarrow: false, sound: false, volume: 50, captions: false};

  try {
    const kept = JSON.parse(localStorage.getItem("tinymush") || "{}");

    for (const name of Object.keys(settings)) {
      if (typeof kept[name] === typeof settings[name]) {
        settings[name] = kept[name];
      }
    }
  } catch {
    // Without storage, the page still works
  }

  function applySettings() {
    document.documentElement.dataset.theme = settings.theme === "light" ? "light" : "dark";
    document.documentElement.style.setProperty("--size", `${Math.min(26, Math.max(11, settings.size))}px`);
    $("size").value = settings.size;
    $("theme").value = settings.theme;
    $("echo").checked = settings.echo;
    $("reader").checked = settings.reader;
    $("links").checked = settings.links;
    $("volume").value = settings.volume;
    $("captions").checked = settings.captions;
    $("sound").setAttribute("aria-pressed", settings.sound);
    $("sound").textContent = settings.sound ? "Sound on" : "Sound off";
    describe();
  }

  function keepSettings() {
    try {
      localStorage.setItem("tinymush", JSON.stringify(settings));
    } catch {
      // The same
    }
  }

  function changeSettings() {
    settings.size = Number($("size").value);
    settings.theme = $("theme").value;
    settings.echo = $("echo").checked;
    settings.reader = $("reader").checked;
    settings.links = $("links").checked;
    settings.volume = Number($("volume").value);
    settings.captions = $("captions").checked;
    keepSettings();
    applySettings();
    sounds.apply();
  }

  /* ---- Text of the game, with its colors ---- */

  const plain = () => ({fg: null, bg: null, bold: false, faint: false, italic: false, underline: false, inverse: false, strike: false});
  let style = plain();

  function color(number) {
    if (number < 16) {
      return `var(--c${number})`;
    }

    if (number < 232) {
      const part = (value) => (value ? 55 + 40 * value : 0);
      const cube = number - 16;
      return `rgb(${part(Math.floor(cube / 36))} ${part(Math.floor(cube / 6) % 6)} ${part(cube % 6)})`;
    }

    const gray = 8 + 10 * (number - 232);
    return `rgb(${gray} ${gray} ${gray})`;
  }

  /* The game sends its 16 usual colors this way to the characters with the flag COLOR24BIT. Dark blue on black
     cannot be read: the page uses its own colors for them, like a terminal does */
  const USUAL = ["0 0 0", "128 0 0", "0 128 0", "128 128 0", "0 0 128", "128 0 128", "0 128 128", "192 192 192",
    "128 128 128", "255 0 0", "0 255 0", "255 255 0", "0 0 255", "255 0 255", "0 255 255", "255 255 255"];

  /* 38;5;n or 38;2;r;g;b: returns the color, or null, and removes its codes */
  function longColor(codes) {
    const kind = codes.shift();
    const values = codes.splice(0, kind === 5 ? 1 : kind === 2 ? 3 : 0);

    if (!values.length || values.some((value) => !(value >= 0 && value <= 255))) {
      return null;
    }

    if (kind === 5) {
      return values[0];
    }

    const usual = USUAL.indexOf(values.join(" "));
    return usual >= 0 ? usual : `rgb(${values.join(" ")})`;
  }

  function changeStyle(text) {
    const codes = text.split(/[;:]/).map(Number);

    while (codes.length) {
      const code = codes.shift();

      if (code === 0) style = plain();
      else if (code === 1) style.bold = true;
      else if (code === 2) style.faint = true;
      else if (code === 3) style.italic = true;
      else if (code === 4) style.underline = true;
      else if (code === 7) style.inverse = true;
      else if (code === 9) style.strike = true;
      else if (code === 22) style.bold = style.faint = false;
      else if (code === 23) style.italic = false;
      else if (code === 24) style.underline = false;
      else if (code === 27) style.inverse = false;
      else if (code === 29) style.strike = false;
      else if (code >= 30 && code <= 37) style.fg = code - 30;
      else if (code === 38) style.fg = longColor(codes);
      else if (code === 39) style.fg = null;
      else if (code >= 40 && code <= 47) style.bg = code - 40;
      else if (code === 48) style.bg = longColor(codes);
      else if (code === 49) style.bg = null;
      else if (code >= 90 && code <= 97) style.fg = code - 82;
      else if (code >= 100 && code <= 107) style.bg = code - 92;
    }
  }

  function css(value) {
    return typeof value === "number" ? color(value) : value;
  }

  function addPiece(parent, text) {
    const bright = style.bold && typeof style.fg === "number" && style.fg < 8;
    let front = css(bright ? style.fg + 8 : style.fg), back = css(style.bg);

    if (style.inverse) {
      [front, back] = [back || "var(--ground)", front || "var(--text)"];
    }

    const lines = [style.underline && "underline", style.strike && "line-through"].filter(Boolean).join(" ");

    if (!front && !back && !style.bold && !style.faint && !style.italic && !lines) {
      parent.append(text);
      return;
    }

    const span = document.createElement("span");

    span.textContent = text;
    span.style.color = front || "";
    span.style.backgroundColor = back || "";
    span.style.fontWeight = style.bold ? "bold" : "";
    span.style.fontStyle = style.italic ? "italic" : "";
    span.style.opacity = style.faint ? ".7" : "";
    span.style.textDecoration = lines;
    parent.append(span);
  }

  /* Addresses become links. Only http and https: the text comes from the players */
  function addText(parent, text, inLink = false) {
    let start = 0;

    if (inLink) {
      addPiece(parent, text);
      return;
    }

    for (const found of text.matchAll(/\bhttps?:\/\/[^\s<>"']*[^\s<>"'.,;:!?)\]}]/gi)) {
      if (found.index > start) {
        addPiece(parent, text.slice(start, found.index));
      }

      const link = document.createElement("a");

      link.href = found[0];
      link.target = "_blank";
      link.rel = "noopener noreferrer nofollow";
      addPiece(link, found[0]);
      parent.append(link);
      start = found.index + found[0].length;
    }

    if (start < text.length) {
      addPiece(parent, text.slice(start));
    }
  }

  /*
   * The command of a link of the game (OSC 8). send: types it, prompt: writes it in the line of the player, who reads
   * it first. The page always shows it. Everything else is only text: a link never goes to another site
   */
  function readLink(address) {
    const found = /^(send|prompt):([^?]*)$/.exec(address);

    if (!found) {
      return null;
    }

    try {
      const command = decodeURIComponent(found[2]);

      // eslint-disable-next-line no-control-regex
      return command.trim() && command.length <= 200 && !/[\x00-\x1f\x7f]/.test(command) ? {command, send: found[1] === "send"} : null;
    } catch {
      return null;
    }
  }

  function makeLink(parent, link) {
    const button = document.createElement("button");

    button.type = "button";
    button.className = "command";
    button.title = link.command;
    button.addEventListener("click", (event) => {
      if (link.send) {
        typeFor(link.command, event.detail > 0);
      } else {
        line.value = link.command;
        fit();
        line.focus();
      }
    });
    parent.append(button);
    return button;
  }

  const atEnd = () => output.scrollHeight - output.scrollTop - output.clientHeight < 40;

  function goToEnd() {
    output.scrollTop = output.scrollHeight;
    below.hidden = true;
  }

  /* A text of the game in an element: its links, colors, then the other sequences and controls, which are not for a page */
  function addGameText(row, text) {
    let start = 0, place = row;

    for (const found of text.matchAll(/\x1b\]8;[^;\x07\x1b]*;([^\x07\x1b]*)(?:\x07|\x1b\\)|\x1b\[([0-9;:]*)m|\x1b\[[0-9;:?]*[ -/]*[@-~]|\x1b[^[]?|[\x00-\x08\x0b-\x1f\x7f]/g)) {
      if (found.index > start) {
        addText(place, text.slice(start, found.index), place !== row);
      }

      if (found[1] !== undefined) {
        const link = readLink(found[1]);

        place = link ? makeLink(row, link) : row;
      }

      if (found[2] !== undefined) {
        changeStyle(found[2]);
      }

      start = found.index + found[0].length;
    }

    if (start < text.length) {
      addText(place, text.slice(start), place !== row);
    }
  }

  /* The same, for a text that is not in the flow of the game: its colors stay in it */
  function addOtherText(row, text) {
    const before = style;

    style = plain();
    addGameText(row, text);
    style = before;
  }

  function addLine(text, kind) {
    const follow = atEnd(), row = document.createElement("div");

    if (kind) {
      row.className = kind;
      row.textContent = text;
    } else {
      addGameText(row, text);
    }

    output.append(row);

    while (output.childElementCount > MOST_LINES) {
      output.firstElementChild.remove();
    }

    if (follow) {
      goToEnd();
    } else {
      below.hidden = false;
    }
  }

  /* ---- Connection ---- */

  let socket = null, opening = null, lastId = 0, player = null, reason = "", retry = 0, timer = 0;
  const waiting = new Map();

  /* quiet: the page itself shows what a refusal says */
  function request(op, fields = {}, quiet = false) {
    return new Promise((resolve) => {
      if (!socket || socket.readyState !== WebSocket.OPEN) {
        resolve({ok: false, error: "closed", message: "There is no connection to the game."});
        return;
      }

      const id = ++lastId;

      waiting.set(id, {answer: resolve, quiet});
      socket.send(JSON.stringify({...fields, id, op}));
    });
  }

  function address() {
    const url = new URL(".", location.href);

    url.protocol = url.protocol === "https:" ? "wss:" : "ws:";
    return url.href;
  }

  /* Connects if needed. The promise tells if the game answers */
  function open() {
    if (opening) {
      return opening;
    }

    clearTimeout(timer);
    reason = "";
    status.textContent = "Connecting…";
    opening = new Promise((resolve) => {
      const current = new WebSocket(address());

      socket = current;
      current.onmessage = ({data}) => {
        const message = JSON.parse(data);

        if (message.event === "hello") {
          $("game").textContent = document.title = message.game;
          status.textContent = "Connected, no character";
          lastSize = "";
          describe();
          introduce();
          resolve(true);
        } else if (message.event) {
          useEvent(message);
        } else if (waiting.has(message.id)) {
          const {answer, quiet} = waiting.get(message.id);

          waiting.delete(message.id);

          if (message.ok || !quiet) {
            showOutput(message);
          }

          answer(message);
        }
      };
      current.onclose = () => {
        opening = null;
        socket = null;
        resolve(false);

        for (const {answer} of waiting.values()) {
          answer({ok: false, error: "closed", message: "The connection is closed."});
        }

        waiting.clear();
        closed();
      };
    });
    return opening;
  }

  function showOutput(message) {
    for (const text of message.output || []) {
      addLine(text);
    }

    if (message.truncated) {
      addLine("The end of this text is missing: it is too long.", "notice");
    }
  }

  function useEvent(message) {
    if (message.event === "text") {
      addLine(message.text);
    } else if (message.event === "logout") {
      leave();
      introduce();
      welcome();
    } else if (message.event === "data") {
      panels.receive(message.name, message.value);
      messages.receive(message.name, message.value);
      sounds.receive(message.name, message.value);
    } else if (message.event === "closed") {
      reason = message.reason;
    }
  }

  function closed() {
    const played = player !== null;

    status.textContent = "Not connected";
    leave();

    if (reason === "refused") {
      addLine("This game does not accept connections from your address.", "notice");
    } else if (reason === "full") {
      addLine("The game has too many connections. Try again later.", "notice");
    } else if (played) {
      addLine(reason === "quit" ? "You left the game." : `The connection is closed${reason ? `: ${reason}` : ""}.`, "notice");
    }

    // After a restart of the game, or a cut: come back to the login screen. Not when a page stays there without a player
    if (played && reason !== "quit") {
      retry = 0;
      tryAgain();
    }
  }

  function tryAgain() {
    if (retry < RETRY_TIMES.length) {
      timer = setTimeout(async () => {
        if (await open()) {
          welcome();
        } else {
          tryAgain();
        }
      }, RETRY_TIMES[retry++]);
    }
  }

  setInterval(() => {
    if (socket && player !== null) {
      request("ping");
    }
  }, PING_TIME);

  /* ---- Panels ---- */

  const NARROW = "(max-width: 47.99rem)"; // The same as in client.css
  const isNarrow = () => matchMedia(NARROW).matches;
  let panelCount = 0, partCount = 0;

  function showPanels() {
    const open = isNarrow() ? settings.panelsNarrow : settings.panels;

    const count = panelCount + partCount;

    $("show-panels").hidden = !count;
    $("show-panels").setAttribute("aria-expanded", open);
    $("panels").hidden = !count || !open;
  }

  /* A click types a command, always shown in the text */
  function typeFor(command, pointer) {
    if (!player) {
      return;
    }

    sendLine(command, true);

    // Ready to type, but on a telephone the keyboard would hide the page
    if (pointer && !matchMedia("(pointer: coarse)").matches) {
      line.focus();
    }
  }

  const messages = createMessages($("messages"), (op, fields) => request(op, fields, true), addOtherText, (count, unread) => {
    partCount = count;
    $("unread").textContent = unread ? ` (${unread} unread)` : "";
    showPanels();
  });

  /* ---- Sounds: the button comes with the first one of the game ---- */

  const sounds = createSounds(settings, (caption) => addLine(`[${caption}]`, "notice"), () => { $("sound").hidden = false; });

  $("sound").addEventListener("click", () => {
    settings.sound = !settings.sound;
    keepSettings();
    applySettings();
    sounds.apply();
  });

  const panels = createPanels($("game-panels"), typeFor, (count) => {
    panelCount = count;
    showPanels();
  });

  matchMedia(NARROW).addEventListener("change", showPanels);
  $("show-panels").addEventListener("click", () => {
    const name = isNarrow() ? "panelsNarrow" : "panels";

    settings[name] = !settings[name];
    keepSettings();
    showPanels();
  });

  /* What this client knows. The game receives it after the login, and then sends its panels */
  function introduce() {
    request("data", {name: "Core.Supports.Set", value: ["Panel 1", "Client.Media 1"]});
  }

  /* ---- Size of the screen ---- */

  let lastSize = "", sizeTimer = 0;

  function describe() {
    const probe = document.createElement("span");

    probe.textContent = "0".repeat(100);
    probe.style.cssText = "";
    probe.style.position = "absolute";
    probe.style.visibility = "hidden";
    probe.style.whiteSpace = "pre";
    output.append(probe);

    const box = probe.getBoundingClientRect(), look = getComputedStyle(output);

    probe.remove();

    const width = Math.floor((output.clientWidth - parseFloat(look.paddingLeft) - parseFloat(look.paddingRight)) / (box.width / 100));
    const height = Math.floor((output.clientHeight - parseFloat(look.paddingTop) - parseFloat(look.paddingBottom)) / parseFloat(look.lineHeight));
    const limit = (value) => Math.min(9999, Math.max(0, value || 0));
    const fields = {name: "TinyMUSH-web", width: limit(width), height: limit(height), colors: "truecolor", screen_reader: settings.reader, data: true, links: settings.links};
    const text = JSON.stringify(fields);

    if (text !== lastSize && socket && socket.readyState === WebSocket.OPEN) {
      lastSize = text;
      request("client", fields);
    }
  }

  new ResizeObserver(() => {
    if (below.hidden) {
      goToEnd();
    }

    clearTimeout(sizeTimer);
    sizeTimer = setTimeout(describe, 300);
  }).observe(output);

  /* ---- Login ---- */

  function showNew(on) {
    $("new").checked = on;
    $("again-label").hidden = !on;
    $("again").required = on;
    $("password").autocomplete = on ? "new-password" : "current-password";
    $("connect").textContent = on ? "Create" : "Connect";
  }

  async function welcome() {
    const answer = await request("welcome");

    if (answer.ok) {
      $("new-label").hidden = !answer.create;
      $("guest").hidden = !answer.guests;

      if (!answer.create) {
        showNew(false);
      }
    }
  }

  function leave() {
    player = null;
    panels.clear();
    messages.clear();
    sounds.clear();
    typing.hidden = true;
    login.hidden = false;
    goToEnd();
  }

  async function enter(op, fields) {
    const buttons = login.querySelectorAll("button");

    $("login-error").textContent = "";
    buttons.forEach((button) => { button.disabled = true; });

    const answer = (await open()) ? await request(op, fields) : {ok: false, message: "The game does not answer. Try again later."};

    buttons.forEach((button) => { button.disabled = false; });

    if (!answer.ok) {
      const last = (answer.output || []).filter((text) => text.trim()).pop();

      $("login-error").textContent = last ? last.replace(/\x1b\[[0-9;:]*m/g, "") : answer.message;
      $("password").value = $("again").value = "";
      return;
    }

    player = answer.name;
    status.textContent = `Playing as ${player}`;
    $("password").value = $("again").value = "";
    showNew(false);
    login.hidden = true;
    typing.hidden = false;
    line.focus();
    goToEnd();
    messages.start(player);
  }

  login.addEventListener("submit", (event) => {
    event.preventDefault();

    const create = $("new").checked, name = $("name").value.trim(), password = $("password").value;

    if (create && password !== $("again").value) {
      $("login-error").textContent = "The two passwords are not the same.";
      return;
    }

    enter(create ? "create" : "login", {name, password});
  });
  $("guest").addEventListener("click", () => enter("guest"));
  $("new").addEventListener("change", () => showNew($("new").checked));

  /* ---- Typing ---- */

  const past = [];
  let place = 0, draft = "";

  function fit() {
    line.style.height = "auto";
    line.style.height = `${line.scrollHeight + 2}px`;
  }

  function recall(step) {
    const next = place + step;

    if (next < 0 || next > past.length) {
      return;
    }

    if (place === past.length) {
      draft = line.value;
    }

    place = next;
    line.value = place === past.length ? draft : past[place];
    line.setSelectionRange(line.value.length, line.value.length);
    fit();
  }

  async function sendLine(text, always = false) {
    if (settings.echo || always) {
      addLine(SECRET.test(text) ? `> ${text.trim().split(/\s/, 1)[0]} …` : `> ${text}`, "typed");
    }

    const answer = await request("command", {text});

    if (!answer.ok) {
      addLine(answer.message, "notice");
    }
  }

  typing.addEventListener("submit", (event) => {
    event.preventDefault();

    const text = line.value;

    if (text.trim() && !SECRET.test(text) && past[past.length - 1] !== text) {
      past.push(text);
      past.splice(0, past.length - MOST_HISTORY);
    }

    place = past.length;
    draft = line.value = "";
    fit();
    goToEnd();
    text.split(/\r?\n/).forEach((one) => sendLine(one));
    line.focus();
  });

  line.addEventListener("input", fit);
  line.addEventListener("keydown", (event) => {
    if (event.isComposing || event.altKey || event.metaKey) {
      return;
    }

    if (event.key === "Enter" && !event.shiftKey) {
      event.preventDefault();
      typing.requestSubmit();
    } else if (event.key === "ArrowUp" && !line.value.slice(0, line.selectionStart).includes("\n")) {
      event.preventDefault();
      recall(-1);
    } else if (event.key === "ArrowDown" && !line.value.slice(line.selectionEnd).includes("\n")) {
      event.preventDefault();
      recall(1);
    } else if (event.key === "PageUp" || event.key === "PageDown") {
      event.preventDefault();
      output.scrollBy(0, (event.key === "PageUp" ? -0.9 : 0.9) * output.clientHeight);
    }
  });

  /* ---- The page ---- */

  output.addEventListener("scroll", () => {
    if (atEnd()) {
      below.hidden = true;
    }
  });
  below.addEventListener("click", () => {
    goToEnd();
    (typing.hidden ? output : line).focus();
  });
  $("open-settings").addEventListener("click", () => $("settings").showModal());
  $("settings").addEventListener("input", changeSettings);

  // A reload closes the session
  window.addEventListener("beforeunload", (event) => {
    if (player !== null) {
      event.preventDefault();
    }
  });

  applySettings();
  leave();
  open().then((good) => {
    if (good) {
      welcome();
    } else {
      addLine("The game does not answer. Try again later.", "notice");
    }
  });
})();
