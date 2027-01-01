# Panels in the Web Client

The [web client](API.md#web-client) can show panels beside the text: gauges, timers, values, lists, buttons and a map. It knows nothing of any game: the softcode says what to show. A game that sends no panel keeps a page with only the text.

The panels are messages of [GMCP](API.md#clients-for-players), so other clients can draw them too: only the package `Panel` below is needed. In the game, `help PANELS` is a summary of this page.

## A Complete Example

This works in any game. The panel shows the place of the player, its exits as buttons, and who is there. Type these lines as `#1`, one by one. **If `#1` already has a `@startup`** (`examine me/STARTUP`), add the two `@hook` to it instead of replacing it:

```mush
@create Panels
@set Panels=inherit
&AWAKE Panels=and(hastype(%0,player),hasflag(%0,connected))
&SHOWN Panels=not(hasflag(%0,dark))
&ITEMS Panels=\[[iter(filter(SHOWN,%0),json(object,label,json(string,name(##)),command,json(string,%1 ##)),,\,)]\]
&PLACE Panels=json(object,id,json(string,place),title,json(string,name(%0)),items,json(array,json(object,type,json(string,buttons),label,json(string,Exits),items,u(ITEMS,lexits(%0),goto)),json(object,type,json(string,list),label,json(string,Here),items,u(ITEMS,setdiff(filter(AWAKE,lcon(%0)),%1),look))))
&SEND Panels=oob(setdiff(filter(AWAKE,lcon(%0)),%1),Panel.Set,u(PLACE,%0,%1))
&LEAVES Panels=u(SEND,loc(%#),%#)
&ARRIVES Panels=u(SEND,loc(%#))
@aclientdata Panels=@switch %0=Core.Supports.Set,think oob(%#,Panel.Set,u(PLACE,loc(%#)))
@aconnect Panels=think u(ARRIVES)
@adisconnect Panels=think u(ARRIVES)
think set(me,STARTUP:@hook/before internalgoto=[num(Panels)]/LEAVES;@hook/after internalgoto=[num(Panels)]/ARRIVES)
@trigger me/STARTUP
@tel Panels=[config(master_room)]
```

- The game needs a Master Room: the parameter `master_room` in the configuration file.
- **`INHERIT`** is necessary. Without it, the object does not control the players, and `oob()` sends nothing.
- `@aclientdata` answers a client that has just connected. `@aconnect` and `@adisconnect` tell the players who are already there.
- `@hook` on `internalgoto` follows all the movements: see `wizhelp @hook`. Only `#1` can use it, and it must be set again each time the server starts. A command has one hook of each kind: if `@hook internalgoto` shows that your game already has some, call `u()` with these attributes from yours.
- The buttons use the number of each exit, such as `goto #12`, never its name: see [Commands](#commands).
- `SHOWN` hides what is `DARK`. Change it if your game hides things in another way.

To add your own panel, write its attribute, then send it from the same places. Go to the Master Room first, or write the number of the object in place of `Panels`: its name no longer works from elsewhere. For example, with the health of the player in the attribute `HEALTH`:

```mush
&STATUS Panels=json(object,id,json(string,status),title,json(string,Status),order,json(number,-1),items,json(array,json(object,type,json(string,gauge),key,json(string,health),label,json(string,Health),value,json(number,default(%0/HEALTH,100)),low,json(number,25),color,json(string,green))))
@aclientdata Panels=@switch %0=Core.Supports.Set,think oob(%#,Panel.Set,u(PLACE,loc(%#)))[oob(%#,Panel.Set,u(STATUS,%#))]
```

When the health changes, one short message is enough:

```mush
think oob(<player>,Panel.Update,json(object,id,json(string,status),values,json(object,health,json(number,37))))
```

## Messages

Once connected, the client says what it knows, with the message `Core.Supports.Set ["Panel 1"]`. It reaches `@aclientdata` after the login, right after `@aconnect`: send the panels then. This also happens after a restart. `1` is the version of this format.

| Message | Effect |
|---|---|
| `Panel.Set` | Creates a panel, or replaces the one with the same `id` |
| `Panel.Update` | Changes some values of a panel, and nothing else |
| `Panel.Remove` | Removes a panel: `{"id":"status"}`. Without a value, removes them all |

```json
Panel.Set {"id":"status","title":"Status","order":1,"items":[
  {"type":"gauge","key":"health","label":"Health","value":42,"max":60,"color":"green","low":25},
  {"type":"timer","key":"air","label":"Air","seconds":580,"max":600,"color":"cyan"},
  {"type":"value","key":"money","label":"Money","value":"150 credits"}]}

Panel.Update {"id":"status","values":{"health":37,"money":"140 credits"}}
```

`id` and `key` have letters, digits and `-_.`, at most 40 characters. `title` and `order` are optional: the panels are sorted by `order`, then by arrival.

The panels go away when the player leaves the game.

## Items

`Panel.Update` changes the field in bold of the items that have a `key`.

| `type` | Shows | Fields |
|---|---|---|
| `gauge` | A bar, with its numbers | **`value`**, `max` (100), `min` (0), `color`, `low`: under this percentage, the bar takes the color of an alert |
| `timer` | Time that goes down, with a bar if there is a `max` | **`seconds`** that remain, `max`, `color`. The client counts: do not send a message each second. An empty text hides it |
| `value` | A label and its value | **`value`**: a text or a number, `color` |
| `text` | A paragraph | **`value`**, `color` |
| `list` | Lines, such as who is there | **`items`**: texts, or objects with `label`, `value`, `color` and `command` |
| `buttons` | Buttons | **`items`**: objects with `label` and `command` |
| `map` | Places and the ways between them | **`here`**: the `id` of the place of the player, `places`, `links` |

All of them accept `key` and `label`. The client ignores the types and the fields that it does not know.

**Colors:** `red`, `green`, `yellow`, `blue`, `magenta`, `cyan`, `quiet`, and `accent`, the one of the page. The client chooses the right one for a dark or a light page.

### Map

```json
Panel.Set {"id":"map","title":"Map","items":[
  {"type":"map","key":"map","here":"#12",
   "places":[{"id":"#12","x":0,"y":0,"label":"Hall"},{"id":"#15","x":1,"y":0,"label":"Yard","command":"goto east"}],
   "links":[["#12","#15"]]}]}

Panel.Update {"id":"map","values":{"map":"#15"}}
```

- The `id` of a place is any text or number, such as a dbref. `x` goes to the right and `y` down, from -100 to 100, and 1 is the distance between two neighbors.
- The map keeps `here` in the middle. The player can move it to see the rest.
- `Panel.Update` only changes `here`. If the commands depend on the place of the player, as `goto east` does, send the whole panel again.

## Commands

`command` is the line that a click sends, as if the player typed it, with the same permissions and the same limits. It has one line, of 200 characters at most. The page shows it before the click, and it appears in the text. The client never sends one without a click.

> **Never put a name, or any other text of a player, in a `command`.** The commands of the game evaluate their text: with a name such as `x[set(me,...)]`, even `goto <name>` runs this code with the rights of whoever clicks. Use the number of the object: `goto #12`, `look #15`. The `label` can have the name.

## Limits

- 12 panels, 50 items in each, 100 lines or buttons in an item, 200 places and 400 links in a map, 500 characters in a text. The client does not show what is over.
- A message has at most 16383 characters: `oob()` sends nothing if the JSON is cut. This is about 120 places in a map.
- The texts have no colors of their own, no HTML and no address.

If a panel does not appear, look at the console of the browser: the client writes there the messages that it refuses.
