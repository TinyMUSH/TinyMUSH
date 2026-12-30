/*
 * Sounds of the game: the softcode sends them with oob(), as Client.Media of the MUD Client Media Protocol, which Mudlet
 * also knows. docs/SOUNDS.md describes them.
 *
 * The page only plays the files of its own game, in the directory "sounds" beside it. It ignores the addresses that it
 * receives: another site would learn who listens. A wrong value is ignored.
 */
"use strict";

/*
 * settings: sound (true to play), volume (0 to 100), captions (true to write them). write: shows a caption.
 * found: told once, when the game uses sounds
 */
function createSounds(settings, write, found) {
  const MOST_SOUNDS = 16, MOST_LOADS = 8, MOST_KEPT = 64 * 1024 * 1024, NO_TIME = 0.01;
  const NAME = /^[A-Za-z0-9_-][A-Za-z0-9._-]*(\/[A-Za-z0-9_-][A-Za-z0-9._-]*)*$/;
  const files = new Map();  // Promises of the decoded sounds, the last used at the end
  const playing = new Set();
  const music = new Map();  // Music without end: it starts when the player turns the sounds on
  let context = null, output = null, loads = 0, used = false, turn = 0;

  /* ---- Values of the game ---- */

  // The protocol also accepts numbers and booleans written as texts
  function toNumber(value, min, max, usual) {
    const number = typeof value === "string" && value.trim() ? Number(value) : value;

    return typeof number === "number" && Number.isFinite(number) ? Math.min(max, Math.max(min, number)) : usual;
  }

  const toText = (value) => (typeof value === "string" || typeof value === "number" ? String(value).slice(0, 200) : "");
  const isOn = (value, usual) => (value === undefined ? usual : value === true || value === "true");

  function readSound(value) {
    const name = toText(value.name), type = value.type === undefined ? "sound" : value.type;

    if (name.length > 128 || !NAME.test(name) || (type !== "sound" && type !== "music")) {
      return null;
    }

    const loops = Math.trunc(toNumber(value.loops, -1, 1000, 1)), seconds = (field) => toNumber(field, 0, 3600000, 0) / 1000;

    return {
      name, type, loops: loops === 0 ? 1 : loops, key: toText(value.key), tag: toText(value.tag), caption: toText(value.caption).trim(),
      volume: toNumber(value.volume, 1, 100, 50) / 100, priority: toNumber(value.priority, 1, 100, 0),
      fadein: seconds(value.fadein), fadeout: seconds(value.fadeout), start: seconds(value.start), finish: seconds(value.finish),
      goesOn: isOn(value.continue, true),
    };
  }

  /* ---- Files ---- */

  function forgetOld() {
    let size = 0;

    for (const [name, file] of [...files].reverse()) {
      size += file.size;

      if (size > MOST_KEPT) {
        files.delete(name);
      }
    }
  }

  async function fetchSound(name, file) {
    loads++;

    try {
      const answer = await fetch(new URL(`sounds/${name}`, new URL(".", location.href)), {credentials: "omit", redirect: "error"});

      if (!answer.ok) {
        throw new Error(`the game answers ${answer.status}`);
      }

      const sound = await context.decodeAudioData(await answer.arrayBuffer());

      file.size = sound.length * sound.numberOfChannels * 4;
      return sound;
    } catch (error) {
      console.warn(`${name}: ${error.message}`);
      return null;
    } finally {
      loads--;
    }
  }

  /* A promise of the sound, or of null */
  function load(name) {
    let file = files.get(name);

    if (!file) {
      if (loads >= MOST_LOADS) {
        return Promise.resolve(null);
      }

      file = {size: 0, sound: null};
      file.sound = fetchSound(name, file).then((sound) => {
        if (!sound && files.get(name) === file) {
          files.delete(name); // The next time, ask again
        }

        forgetOld();
        return sound;
      });
    }

    files.delete(name);
    files.set(name, file);
    return file.sound;
  }

  /* ---- Playing ---- */

  /* Before a click or a key, the browsers hold the sounds: they would all come together later */
  const isReady = () => settings.sound && context !== null && context.state === "running";

  function startMusic() {
    for (const one of isReady() ? music.values() : []) {
      if (![...playing].some((other) => other.name === one.name && other.key === one.key)) {
        start(one);
      }
    }
  }

  function wake() {
    if (settings.sound && !context) {
      context = new AudioContext();
      output = context.createGain();
      output.connect(context.destination);
      context.addEventListener("statechange", startMusic);
      applyVolume();
    }

    if (context && settings.sound && context.state !== "running") {
      context.resume().catch(() => {});
    }
  }

  function applyVolume() {
    if (output) {
      output.gain.value = toNumber(settings.volume, 0, 100, 50) / 100;
    }
  }

  function end(one, fade = 0) {
    playing.delete(one);
    one.ended = true;

    if (!one.source) {
      return;
    }

    if (fade > 0) {
      const now = context.currentTime, left = one.end === null ? fade : Math.min(fade, Math.max(NO_TIME, one.end - now));

      one.gain.gain.cancelScheduledValues(now);
      one.gain.gain.setValueAtTime(one.gain.gain.value, now);
      one.gain.gain.linearRampToValueAtTime(0, now + left);
      one.source.stop(now + left);
    } else {
      one.source.stop();
    }
  }

  async function play(wanted) {
    const mine = turn, one = {...wanted, source: null, gain: null, end: null, ended: false};

    playing.add(one); // Already there for the next messages, while it loads

    const sound = await load(one.name);

    if (!sound || one.ended || mine !== turn) {
      playing.delete(one);
      return;
    }

    const from = Math.min(one.start, sound.duration), to = one.finish > from ? Math.min(one.finish, sound.duration) : sound.duration, length = to - from;

    if (length < NO_TIME) {
      playing.delete(one);
      return;
    }

    const now = context.currentTime, total = one.loops < 0 ? null : length * one.loops, gain = context.createGain(), source = context.createBufferSource();

    one.gain = gain;
    one.source = source;
    one.end = total === null ? null : now + total;
    source.buffer = sound;
    source.loop = one.loops !== 1;
    source.loopStart = from;
    source.loopEnd = to;
    source.onended = () => {
      playing.delete(one);
      source.disconnect();
      gain.disconnect();
    };

    const rise = total === null ? one.fadein : Math.min(one.fadein, total), fall = total === null ? 0 : Math.min(one.fadeout, total - rise);

    gain.gain.setValueAtTime(rise > 0 ? 0 : one.volume, now);

    if (rise > 0) {
      gain.gain.linearRampToValueAtTime(one.volume, now + rise);
    }

    if (fall > 0) {
      gain.gain.setValueAtTime(one.volume, now + total - fall);
      gain.gain.linearRampToValueAtTime(0, now + total);
    }

    source.connect(gain).connect(output);
    source.start(now, from);

    if (total !== null) {
      source.stop(now + total);
    }
  }

  /* ---- Messages ---- */

  function start(wanted) {
    const same = [...playing].find((one) => one.type === "music" && one.name === wanted.name && one.key === wanted.key);

    if (wanted.type === "music" && wanted.goesOn && same) {
      same.volume = wanted.volume;

      if (same.gain) {
        same.gain.gain.cancelScheduledValues(context.currentTime);
        same.gain.gain.setTargetAtTime(wanted.volume, context.currentTime, 0.1);
      }

      return;
    }

    if ([...playing].some((one) => one.priority > wanted.priority)) {
      return;
    }

    for (const one of [...playing]) {
      if ((wanted.priority && one.priority < wanted.priority) || (wanted.key && one.key === wanted.key && one.name !== wanted.name) || one === same) {
        end(one);
      }
    }

    if (playing.size < MOST_SOUNDS) {
      play(wanted);
    }
  }

  /* Which ones a message means: those that have all that it tells */
  function chooser(value) {
    const tests = ["name", "type", "tag", "key"].filter((field) => value[field] !== undefined).map((field) => (one) => one[field] === toText(value[field]));

    if (value.priority !== undefined) {
      tests.push((one) => one.priority <= toNumber(value.priority, 1, 100, 0));
    }

    return (one) => tests.every((test) => test(one));
  }

  function stop(value) {
    const isMeant = chooser(value), fade = isOn(value.fadeaway, false) ? toNumber(value.fadeout, 0, 3600000, 5000) / 1000 : 0;

    for (const [name, one] of [...music]) {
      if (isMeant(one)) {
        music.delete(name);
      }
    }

    for (const one of [...playing]) {
      if (isMeant(one)) {
        end(one, fade && (one.fadeout || fade));
      }
    }
  }

  function clear() {
    turn++;
    music.clear();
    [...playing].forEach((one) => end(one));
  }

  for (const kind of ["pointerdown", "keydown"]) {
    document.addEventListener(kind, wake, {capture: true, passive: true});
  }

  return {
    clear,
    names: () => [...playing].filter((one) => one.source).map((one) => one.name),

    /* After a change of the settings, during the click */
    apply() {
      wake();
      applyVolume();

      if (!settings.sound) {
        [...playing].forEach((one) => end(one));
        context?.suspend().catch(() => {});
      } else {
        startMusic();
      }
    },

    receive(name, value) {
      if (!/^Client\.Media\.(Default|Load|Play|Stop)$/.test(name)) {
        return;
      }

      if (!used) {
        used = true;
        found();
      }

      value ??= {};

      if (typeof value !== "object" || Array.isArray(value)) {
        console.warn(`${name}: its value must be an object`, value);
      } else if (name === "Client.Media.Stop") {
        stop(value);
      } else if (name !== "Client.Media.Default") {
        const wanted = readSound(value);

        if (!wanted) {
          console.warn(`${name}: this is not a sound that the page can play`, value);
          return;
        }

        if (name === "Client.Media.Load") {
          if (isReady()) {
            load(wanted.name);
          }

          return;
        }

        if (wanted.type === "music") {
          for (const [other, one] of [...music]) {
            if (wanted.key && one.key === wanted.key) {
              music.delete(other);
            }
          }

          if (wanted.loops < 0 && music.size < MOST_SOUNDS) {
            music.set(wanted.name, wanted);
          }
        }

        if (settings.captions && wanted.caption) {
          write(wanted.caption);
        }

        if (isReady()) {
          start(wanted);
        }
      }
    },
  };
}
