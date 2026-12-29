/*
 * Panels beside the text of the game: the softcode sends them with oob(). "help PANELS" describes them.
 *
 * This file knows nothing of any game. What it receives can come from the players: a wrong value is ignored,
 * and the texts only go in the page with textContent, never as HTML.
 */
"use strict";

/* root: where the panels go. send: types a command for the player. changed: told how many panels there are */
function createPanels(root, send, changed) {
  const MOST_PANELS = 12, MOST_ITEMS = 50, MOST_LINES = 100, MOST_TEXT = 500, MOST_COMMAND = 200;
  const COLORS = new Set(["red", "green", "yellow", "blue", "magenta", "cyan", "quiet", "accent"]);
  const panels = new Map();
  const timers = new Set();
  let arrivals = 0;

  /* ---- Values of the game ---- */

  const isObject = (value) => value !== null && typeof value === "object" && !Array.isArray(value);
  const isNumber = (value) => typeof value === "number" && Number.isFinite(value);
  const isName = (value) => typeof value === "string" && /^[\w.-]{1,40}$/.test(value);

  function toText(value) {
    const text = isNumber(value) ? String(value) : typeof value === "string" ? value : "";

    // eslint-disable-next-line no-control-regex
    return text.replace(/[\x00-\x09\x0b-\x1f\x7f]/g, " ").slice(0, MOST_TEXT);
  }

  function toCommand(value) {
    // eslint-disable-next-line no-control-regex
    return typeof value === "string" && value.trim() && value.length <= MOST_COMMAND && !/[\x00-\x1f\x7f]/.test(value) ? value : null;
  }

  /* ---- Pieces of the page ---- */

  function make(tag, name, parent, text = "") {
    const element = document.createElement(tag);

    element.className = name;
    element.textContent = text;
    parent?.append(element);
    return element;
  }

  function paint(element, color) {
    if (COLORS.has(color)) {
      element.dataset.color = color;
    }
  }

  /* A label and a value on the same line. Returns the element of the value */
  function makeRow(parent, item) {
    const row = make("div", "row", parent), label = toText(item.label);

    if (label) {
      make("span", "label", row, label);
    }

    return make("span", "number", row);
  }

  function makeBar(parent, color) {
    const bar = make("div", "bar", parent), part = make("div", "part", bar);

    paint(bar, color);
    return (share) => { part.style.width = `${100 * Math.min(1, Math.max(0, share || 0))}%`; };
  }

  function makeButton(parent, label, command) {
    const button = make("button", "", parent, label);

    button.type = "button";
    button.title = command;
    button.addEventListener("click", (event) => send(command, event.detail > 0));
    return button;
  }

  /* ---- Items. Each function fills its element, and returns the one that changes its main value ---- */

  const kinds = new Map(Object.entries({
    gauge(element, item) {
      const min = isNumber(item.min) ? item.min : 0, max = isNumber(item.max) ? item.max : 100;
      const number = makeRow(element, item), fill = makeBar(element, item.color);

      element.setAttribute("role", "meter");
      element.setAttribute("aria-label", toText(item.label));
      element.setAttribute("aria-valuemin", min);
      element.setAttribute("aria-valuemax", max);

      return (value) => {
        if (isNumber(value)) {
          const share = max > min ? (value - min) / (max - min) : 0;

          number.textContent = `${value} / ${max}`;
          element.setAttribute("aria-valuenow", Math.min(max, Math.max(min, value)));
          element.setAttribute("aria-valuetext", number.textContent);
          element.classList.toggle("low", isNumber(item.low) && share * 100 < item.low);
          fill(share);
        }
      };
    },

    timer(element, item) {
      const number = makeRow(element, item), fill = isNumber(item.max) && item.max > 0 ? makeBar(element, item.color) : null;
      const timer = {element, end: 0};

      element.setAttribute("role", "timer");
      paint(number, fill ? null : item.color);
      timer.show = () => {
        const left = Math.max(0, Math.ceil((timer.end - Date.now()) / 1000));
        const two = (value) => String(value).padStart(2, "0");
        const hours = Math.floor(left / 3600), minutes = Math.floor(left / 60) % 60;

        const text = `${hours ? `${hours}:${two(minutes)}` : minutes}:${two(left % 60)}`;

        if (number.textContent !== text) {
          number.textContent = text;
          fill?.(left / item.max);
        }

        if (!left) {
          timers.delete(timer);
        }
      };

      return (seconds) => {
        timers.delete(timer);
        element.hidden = !isNumber(seconds);

        if (isNumber(seconds)) {
          timer.end = Date.now() + 1000 * seconds;
          timers.add(timer);
          timer.show();
        }
      };
    },

    value(element, item) {
      const number = makeRow(element, item);

      paint(number, item.color);
      return (value) => { number.textContent = toText(value); };
    },

    text(element, item) {
      if (toText(item.label)) {
        make("div", "label", element, toText(item.label));
      }

      const text = make("p", "", element);

      paint(text, item.color);
      return (value) => { text.textContent = toText(value); };
    },

    list(element, item) {
      const label = toText(item.label);

      if (label) {
        make("div", "label", element, label);
      }

      const list = make("ul", "", element);

      return (lines) => {
        if (!Array.isArray(lines)) {
          return;
        }

        list.replaceChildren();

        for (const line of lines.slice(0, MOST_LINES)) {
          const entry = isObject(line) ? line : {label: line}, command = toCommand(entry.command), row = make("li", "row", list);
          const name = command ? makeButton(row, toText(entry.label) || command, command) : make("span", "", row, toText(entry.label));

          paint(name, entry.color);

          if (entry.value !== undefined) {
            make("span", "number", row, toText(entry.value));
          }
        }
      };
    },

    buttons(element, item) {
      const label = toText(item.label);

      if (label) {
        make("div", "label", element, label);
      }

      const row = make("div", "choices", element);

      return (buttons) => {
        if (!Array.isArray(buttons)) {
          return;
        }

        row.replaceChildren();

        for (const button of buttons.slice(0, MOST_LINES)) {
          const command = isObject(button) ? toCommand(button.command) : null;

          if (command) {
            makeButton(row, toText(button.label) || command, command);
          }
        }
      };
    },
  }));

  const mainField = new Map([["timer", "seconds"], ["list", "items"], ["buttons", "items"]]);

  /* ---- Panels ---- */

  /* The game often replaces a panel, also after a click in it: the keyboard stays at the same button */
  function keepFocus(section, change) {
    const place = [...section.querySelectorAll("button")].indexOf(document.activeElement);

    change();

    if (place >= 0) {
      const buttons = section.querySelectorAll("button");

      if (buttons.length) {
        buttons[Math.min(place, buttons.length - 1)].focus({preventScroll: true});
      } else {
        section.focus({preventScroll: true});
      }
    }
  }

  function forgetTimers(section) {
    for (const timer of timers) {
      if (section.contains(timer.element)) {
        timers.delete(timer);
      }
    }
  }

  function set(value) {
    if (!isName(value.id) || !Array.isArray(value.items)) {
      return "it needs an id and items";
    }

    let panel = panels.get(value.id);

    if (!panel) {
      if (panels.size >= MOST_PANELS) {
        return `there are already ${MOST_PANELS} panels`;
      }

      panel = {section: make("section", "panel", null), arrival: arrivals++};
      panel.section.tabIndex = -1;
      panels.set(value.id, panel);
    }

    const {section} = panel, title = toText(value.title), scroll = root.scrollTop;

    panel.order = isNumber(value.order) ? value.order : 0;
    panel.changes = new Map();
    keepFocus(section, () => {
      forgetTimers(section);
      section.replaceChildren();
      section.setAttribute("aria-label", title || value.id);

      if (title) {
        make("h2", "", section, title);
      }

      for (const item of value.items.slice(0, MOST_ITEMS)) {
        const fill = isObject(item) ? kinds.get(item.type) : null;

        if (fill) {
          const change = fill(make("div", `item ${item.type}`, section), item);

          change(item[mainField.get(item.type) || "value"]);

          if (isName(item.key)) {
            panel.changes.set(item.key, change);
          }
        }
      }

      // A panel that keeps its place must not move: the browser would lose the focus
      const next = [...panels.values()].filter((other) => other !== panel && other.section.isConnected)
        .sort((a, b) => a.order - b.order || a.arrival - b.arrival)
        .find((other) => other.order > panel.order || (other.order === panel.order && other.arrival > panel.arrival));

      if (!section.isConnected || section.nextElementSibling !== (next ? next.section : null)) {
        root.insertBefore(section, next ? next.section : null);
      }
    });
    root.scrollTop = scroll;
    changed(panels.size);
    return null;
  }

  function update(value) {
    const panel = panels.get(value.id);

    if (!isObject(value.values)) {
      return "it needs values";
    }

    if (panel) {
      keepFocus(panel.section, () => {
        for (const [key, change] of panel.changes) {
          if (Object.hasOwn(value.values, key)) {
            change(value.values[key]);
          }
        }
      });
    }

    return null;
  }

  function remove(id) {
    const panel = panels.get(id);

    if (panel) {
      forgetTimers(panel.section);
      panel.section.remove();
      panels.delete(id);
      changed(panels.size);
    }
  }

  function clear() {
    [...panels.keys()].forEach(remove);
  }

  // Several times by second, so that no second is late
  setInterval(() => timers.forEach((timer) => timer.show()), 250);

  return {
    clear,

    /* A message of the game. Those that are not for the panels are ignored */
    receive(name, value) {
      let problem = null;

      if (name === "Panel.Remove" && (value === undefined || (isObject(value) && value.id === undefined))) {
        clear();
      } else if (name !== "Panel.Set" && name !== "Panel.Update" && name !== "Panel.Remove") {
        return;
      } else if (!isObject(value)) {
        problem = "its value must be an object";
      } else if (name === "Panel.Remove") {
        remove(value.id);
      } else {
        problem = name === "Panel.Set" ? set(value) : update(value);
      }

      if (problem) {
        console.warn(`${name}: ${problem}`, value);
      }
    },
  };
}
