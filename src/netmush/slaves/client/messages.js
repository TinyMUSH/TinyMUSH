/*
 * Mail and bulletin board, beside the text of the game. They use the operations that the modules mail and bbs add to
 * the API (docs/API.md): without a module, or for a player who cannot use it, its part does not appear.
 *
 * Players write these texts: they only go in the page with textContent, or with the function show(), never as HTML.
 */
"use strict";

/*
 * root: where they go. ask: sends a request, and promises its answer. show: writes a text with its colors in an element.
 * changed: told how many parts there are, and how many messages the player did not read
 */
function createMessages(root, ask, show, changed) {
  const WAIT = 300; // Several changes at the same time need one request
  let visit = null, lastPlayer = null;

  /* ---- Pieces of the page ---- */

  function make(tag, name, parent, text = "") {
    const element = document.createElement(tag);

    element.className = name;
    element.textContent = text;
    parent?.append(element);
    return element;
  }

  function makeButton(parent, label, action, key = label) {
    const button = make("button", "", parent, label);

    button.type = "button";
    button.dataset.key = key;
    button.addEventListener("click", action);
    return button;
  }

  function makeTime(parent, seconds) {
    const time = make("time", "", parent), date = new Date(seconds * 1000);

    if (Number.isFinite(seconds) && !Number.isNaN(date.getTime())) {
      const today = date.toDateString() === new Date().toDateString();

      time.dateTime = date.toISOString();
      time.title = date.toLocaleString();
      time.textContent = today ? date.toLocaleTimeString([], {hour: "2-digit", minute: "2-digit"}) : date.toLocaleDateString([], {year: "numeric", month: "short", day: "numeric"});
    }
  }

  /* Messages of a list: a button with the title, then who wrote it and when */
  function makeList(parent, messages, key, titleOf, timeOf, action) {
    const list = make("ul", "letters", parent);

    for (const message of messages) {
      const item = make("li", message.read ? "" : "unread", list);
      const button = makeButton(item, "", () => action(message), `m${message[key]}`);
      const about = make("p", "about", item, message.cleared ? `${message.name}, deleted ` : `${message.name} `);

      if (!message.read) {
        make("span", "hidden-label", button, "Unread: ");
      }

      button.append(titleOf(message));
      item.classList.toggle("gone", message.cleared === true);
      makeTime(about, timeOf(message));
    }

    return list;
  }

  function makeField(parent, label, tag, value, limit) {
    const holder = make("label", "", parent, label), field = make(tag, "", holder);

    field.value = value;
    field.maxLength = limit;
    field.required = true;
    return field;
  }

  /* What the game says of a refusal: its own words if there are some */
  function explain(answer) {
    // eslint-disable-next-line no-control-regex
    const said = (answer.output || []).map((text) => text.replace(/\x1b\[[0-9;:]*m/g, "").trim()).filter(Boolean);

    return said.length ? said.join(" ") : answer.message || "The game does not answer.";
  }

  /* ---- One part: a title that opens it, then one view at a time ---- */

  function createPart(title, first) {
    const section = make("section", "panel", null), heading = make("h2", "", section), toggle = makeButton(heading, title, () => open(!isOpen), "toggle");
    const count = make("span", "count", toggle), body = make("div", "messages", section);
    let isOpen = false, view = first, turn = 0, timer = 0;

    toggle.setAttribute("aria-expanded", "false");
    section.setAttribute("aria-label", title);
    body.hidden = true;

    function open(on) {
      isOpen = on;
      body.hidden = !on;
      toggle.setAttribute("aria-expanded", on);

      if (on) {
        go(view, false);
      }
    }

    /* Shows a view. Each one asks what it needs, then returns the function that fills the page */
    async function go(next, focus = true) {
      const mine = ++turn;

      view = next;

      const fill = await next();

      // Something else was asked since, or the player left
      if (mine !== turn || !fill) {
        return;
      }

      const place = root.parentElement, scroll = place.scrollTop, key = body.contains(document.activeElement) ? document.activeElement.dataset.key : null;
      const fresh = make("div", "messages", null);

      fill(fresh);
      body.replaceChildren(...fresh.childNodes);
      place.scrollTop = scroll;

      if (focus) {
        (body.querySelector("[autofocus]") || body.querySelector("button, input") || toggle).focus();
        section.scrollIntoView({block: "nearest"});
      } else if (key !== null) {
        ([...body.querySelectorAll("[data-key]")].find((element) => element.dataset.key === key) || toggle).focus();
      }
    }

    return {
      section, go,
      isShown: (wanted) => isOpen && view === wanted,
      unread(number) {
        count.textContent = number ? ` ${number} unread` : "";
      },
      /* Later, and once for several calls */
      soon(action) {
        clearTimeout(timer);
        timer = setTimeout(action, WAIT);
      },
      stop() {
        turn++;
        clearTimeout(timer);
        section.remove();
      },
    };
  }

  function makeProblem(parent, answer) {
    make("p", "problem", parent, answer ? explain(answer) : "").setAttribute("role", "alert");
  }

  /* A text to write. fields: [name, label, longest]. The draft keeps what the player typed */
  function makeForm(parent, draft, fields, action, cancel) {
    const form = make("form", "", parent), inputs = {};

    for (const [name, label, limit] of fields) {
      inputs[name] = makeField(form, label, name === "text" ? "textarea" : "input", draft[name] || "", limit);
      inputs[name].dataset.key = name;
      inputs[name].addEventListener("input", () => { draft[name] = inputs[name].value; });
    }

    inputs.text.rows = 8;
    (fields.map(([name]) => inputs[name]).find((input) => !input.value) || inputs.text).setAttribute("autofocus", "");
    inputs.text.addEventListener("keydown", (event) => {
      if (event.key === "Enter" && (event.ctrlKey || event.metaKey) && !event.isComposing) {
        event.preventDefault();
        form.requestSubmit();
      }
    });

    const problem = make("p", "problem", form), buttons = make("div", "choices", form), send = make("button", "", buttons, "Send");

    send.type = "submit";
    problem.setAttribute("role", "alert");
    makeButton(buttons, "Cancel", cancel);
    form.addEventListener("submit", async (event) => {
      event.preventDefault();

      if (send.disabled) {
        return;
      }

      send.disabled = true;
      problem.textContent = "";

      const answer = await action();

      send.disabled = false;

      if (!answer.ok) {
        problem.textContent = explain(answer);
      }
    });
  }

  /* Messages by pages, the last ones first. key: the name of their number */
  function createPages(key) {
    const pages = {list: [], more: false};

    return Object.assign(pages, {
      clear() {
        pages.list = [];
        pages.more = false;
      },
      /* The first page again. The older ones, that the player asked for, stay if nothing is missing between them */
      refresh(found) {
        const last = found.messages[found.messages.length - 1];
        const follows = found.more && pages.list.some((message) => message[key] === last[key]);
        const older = follows ? pages.list.filter((message) => message[key] < last[key]) : [];

        pages.more = older.length ? pages.more : found.more;
        pages.list = [...found.messages, ...older];
      },
      last: () => pages.list[pages.list.length - 1][key],
      add(found, before) {
        if (pages.list.length && pages.last() === before) {
          pages.list.push(...found.messages);
          pages.more = found.more;
        }
      },
    });
  }

  function reply(title) {
    return /^re:/i.test(title) ? title : `Re: ${title}`;
  }

  /* ---- Mail ---- */

  let mail = null, letter = {};

  function createMail(answer) {
    const pages = createPages("mail"), part = createPart("Mail", list);
    let known = answer; // An answer that the next view of the list uses instead of asking

    function use(found) {
      pages.refresh(found);
      setUnread(found.unread);
    }

    function setUnread(number) {
      part.unread(number);
      mail.unread = number;
      report();
    }

    async function list() {
      const found = known || await ask("mail_list");

      if (found.ok && found !== known) {
        use(found);
      }

      known = null;
      return (body) => {
        makeButton(make("div", "choices", body), "Write a message", () => part.go(write));

        if (!found.ok) {
          makeProblem(body, found);
          return;
        }

        if (!pages.list.length) {
          make("p", "about", body, found.folder ? `No message in folder ${found.folder}.` : "No message.");
        }

        makeList(body, pages.list, "mail", (message) => `${message.urgent ? "Urgent: " : ""}${message.subject}`, (message) => message.sent, (message) => part.go(() => read(message.mail)));

        if (pages.more) {
          makeButton(body, "Older messages", async () => {
            const before = pages.last(), next = await ask("mail_list", {before});

            if (next.ok && part.isShown(list)) {
              pages.add(next, before);
              known = next;
              part.go(list, false);
            }
          });
        }
      };
    }

    async function read(number) {
      const found = await ask("mail_read", {mail: number});

      return (body) => {
        const buttons = make("div", "choices", body);

        makeButton(buttons, "Back", () => part.go(list));

        if (!found.ok) {
          makeProblem(body, found);
          return;
        }

        if (found.from) {
          makeButton(buttons, "Reply", () => {
            letter = {to: /\s/.test(found.name) ? `"${found.name}"` : found.name, subject: reply(found.subject)};
            part.go(write);
          });
        }

        makeButton(buttons, found.cleared ? "Restore" : "Delete", async () => {
          await ask(found.cleared ? "mail_unclear" : "mail_clear", {mail: number});
          part.go(found.cleared ? () => read(number) : list);
        });
        make("h3", "", body, found.subject);

        const about = make("p", "about", body, `From ${found.name}, to ${found.to}${found.cc ? `, copy to ${found.cc}` : ""}. `);

        makeTime(about, found.sent);

        if (found.cleared) {
          make("p", "about", body, "Deleted: it goes away when you leave the game.");
        }

        show(make("div", "letter", body), found.text);
      };
    }

    async function write() {
      return (body) => makeForm(body, letter, [["to", "To", 1000], ["subject", "Subject", 200], ["text", "Text", 15000]], async () => {
        const sent = await ask("mail_send", {to: letter.to, subject: letter.subject, text: letter.text});

        if (sent.ok) {
          letter = {};
          part.go(list);
        }

        return sent;
      }, () => {
        letter = {};
        part.go(list);
      });
    }

    return {
      part, unread: 0, start: () => use(answer),
      receive(value) {
        if (Number.isInteger(value?.unread) && value.unread >= 0) {
          setUnread(value.unread);
        }

        if (part.isShown(list)) {
          part.soon(() => part.isShown(list) && part.go(list, false));
        }
      },
    };
  }

  /* ---- Bulletin board ---- */

  let board = null, post = {};

  function createBoard(answer) {
    const pages = createPages("post"), part = createPart("Bulletin board", list);
    let known = answer, group = null, knownTitles = null;

    function use(found) {
      const joined = found.groups.filter((one) => one.joined);

      board.unread = joined.reduce((sum, one) => sum + one.unread, 0);
      part.unread(board.unread);
      report();
      return joined;
    }

    async function list() {
      const found = known || await ask("board_groups");

      known = null;

      const groups = found.ok ? use(found) : [];

      return (body) => {
        if (!found.ok) {
          makeProblem(body, found);
        } else if (!groups.length) {
          make("p", "about", body, "No group.");
        }

        const items = make("ul", "letters", body);

        for (const one of groups) {
          const item = make("li", one.unread ? "unread" : "", items);

          makeButton(item, one.name, () => enter(one.group), `g${one.group}`);
          make("p", "about", item, `${one.count} message${one.count === 1 ? "" : "s"}${one.unread ? `, ${one.unread} unread` : ""}`);
        }
      };
    }

    function enter(number) {
      if (group !== number) {
        pages.clear();
      }

      group = number;
      part.go(titles);
    }

    async function titles() {
      const number = group, found = knownTitles || await ask("board_list", {group: number});

      if (found.ok && found !== knownTitles && group === number) {
        pages.refresh(found);
      }

      knownTitles = null;
      return (body) => {
        const buttons = make("div", "choices", body);

        makeButton(buttons, "Back", () => part.go(list));

        if (!found.ok) {
          makeProblem(body, found);
          return;
        }

        if (found.writable) {
          makeButton(buttons, "Write a message", () => {
            post = post.group === number ? post : {group: number};
            part.go(write);
          });
        }

        if (pages.list.some((message) => !message.read)) {
          makeButton(buttons, "Mark all as read", async () => {
            await ask("board_catchup", {group: number});
            enter(number);
          });
        }

        make("h3", "", body, found.name);

        if (!pages.list.length) {
          make("p", "about", body, "No message.");
        }

        makeList(body, pages.list, "post", (message) => message.title, (message) => message.posted, (message) => part.go(() => read(number, message.post, found.writable)));

        if (pages.more) {
          makeButton(body, "Older messages", async () => {
            const before = pages.last(), next = await ask("board_list", {group: number, before});

            if (next.ok && group === number && part.isShown(titles)) {
              pages.add(next, before);
              knownTitles = next;
              part.go(titles, false);
            }
          });
        }
      };
    }

    async function read(number, id, writable) {
      const found = await ask("board_read", {group: number, post: id});

      return (body) => {
        const buttons = make("div", "choices", body);

        makeButton(buttons, "Back", () => enter(number));

        if (!found.ok) {
          makeProblem(body, found);
          return;
        }

        if (writable) {
          makeButton(buttons, "Reply", () => {
            post = {group: number, title: reply(found.title).slice(0, 120)};
            part.go(write);
          });
        }

        if (found.own) {
          let sure = false;
          const remove = makeButton(buttons, "Delete", async () => {
            if (sure) {
              await ask("board_remove", {group: number, post: id});
              enter(number);
            } else {
              sure = true;
              remove.textContent = "Delete for everybody?";
            }
          });
        }

        make("h3", "", body, found.title);
        makeTime(make("p", "about", body, `By ${found.name}, `), found.posted);
        show(make("div", "letter", body), found.text);
      };
    }

    async function write() {
      const number = post.group;

      return (body) => makeForm(body, post, [["title", "Title", 120], ["text", "Text", 15000]], async () => {
        const sent = await ask("board_post", {group: number, title: post.title, text: post.text});

        if (sent.ok) {
          post = {};
          enter(number);
        }

        return sent;
      }, () => {
        post = {};
        enter(number);
      });
    }

    return {
      part, unread: 0, start: () => use(answer),
      receive() {
        part.soon(async () => {
          if (part.isShown(list)) {
            part.go(list, false);
            return;
          }

          const found = await ask("board_groups");

          if (found.ok && board) {
            use(found);
          }

          if (board && part.isShown(titles)) {
            part.go(titles, false);
          }
        });
      },
    };
  }

  /* ---- Both ---- */

  function report() {
    const parts = [mail, board].filter(Boolean);

    changed(parts.length, parts.reduce((sum, one) => sum + one.unread, 0));
  }

  function clear() {
    for (const one of [mail, board]) {
      one?.part.stop();
    }

    mail = board = visit = null;
    report();
  }

  return {
    clear,

    /* A player enters. The drafts stay for them after a cut, but not for somebody else */
    async start(name) {
      const mine = {};

      clear();
      visit = mine;

      if (lastPlayer !== name) {
        lastPlayer = name;
        letter = {};
        post = {};
      }

      const [letters, groups] = await Promise.all([ask("mail_list"), ask("board_groups")]);

      if (visit !== mine) {
        return;
      }

      if (letters.ok) {
        mail = createMail(letters);
        root.append(mail.part.section);
        mail.start();
      }

      if (groups.ok) {
        board = createBoard(groups);
        root.append(board.part.section);
        board.start();
      }
    },

    /* What the modules tell: the rest is ignored */
    receive(name, value) {
      if (name === "Mail.Changed") {
        mail?.receive(value);
      } else if (name === "Board.Changed") {
        board?.receive();
      }
    },
  };
}
