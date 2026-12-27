# The declaration format, version 1

The Luau and C++ libraries speak this for you. Read on for a settings file, or to talk to Mod Settings from
something else.

## A declaration

| Field | | What it is |
| --- | --- | --- |
| `version` | needed | 1 |
| `id` | needed | 1 to 48 letters, digits, `_` or `-`. Never change it: values are saved under it |
| `name` | needed | Its line in the VISE Plugins list and the title of its page |
| `rows` | needed | 1 to 128 rows, shown in this order |
| `file` | | The mod's own `.txt`, `.ini` or `.cfg`, from the game folder. Values are then kept there and nowhere else |
| `needs` | | A file that must exist, or the mod is not listed |

Every row:

| Field | | What it is |
| --- | --- | --- |
| `kind` | needed | `switch`, `number` or `list` |
| `key` | needed | As `id`; once in a mod |
| `label` | needed | |
| `help` | | Shown when the row is chosen |
| `default` | needed | `true` or `false`; a whole number; or an option's place, from 1 |
| `value` | | The value the mod knows. Used until something is saved here |
| `low`, `high` | number | Whole numbers |
| `restart` | | `true`: your mod reads it only when the game starts. The page says so, and marks the row after a change until the restart. Do not repeat it in `help` |
| `lower_warning` | number | For a number that can lose something when lowered: the text of a question the player must say yes to. It comes when they leave the page; until then nothing is saved. `{value}` becomes the new number. With `restart` it is asked only below the value the game started with, and also offers to quit the game |
| `options` | list | 2 to 96 texts. With `file`, each can be `{"label": "Page Up", "value": "PAGEUP"}`: `value` is the word in the file |
| `section`, `name` | with `file` | Its line, when it is under an `[ini section]` or not named as `key` |

Texts are 1 to 255 bytes of UTF-8 without line breaks. Unknown fields are ignored.

In a `file`, `#` and `;` start a comment, capitals do not matter, and the last line with a name counts. A switch
may be `1`/`0`, `true`/`false`, `on`/`off` or `yes`/`no`, and is written back in the same words. A list word that no
option has is shown as "Set in the file" and kept. A row whose line is missing is hidden.

## Settings files

`plugins/mod_settings/*.json` beside `vise_core.dll`, one declaration each. They are read when the game starts.

## Events

Over VISE's event bus. Payloads are JSON.

| Event | From | Payload |
| --- | --- | --- |
| `mod-settings:declare` | mod | A declaration. Saying it again replaces it |
| `mod-settings:values` | plugin | It was accepted: `{"mod", "values": {key: value}}` |
| `mod-settings:refused` | plugin | It was not: `{"mod", "why"}` |
| `mod-settings:changed` | plugin | The player changed one: `{"mod", "key", "value"}` |
| `mod-settings:set` | mod | The mod changed one: `{"mod", "key", "value"}`. No answer |
| `mod-settings:remove` | mod | `{"mod"}`: its page goes, the saved values stay |

A value is `true`/`false` for a switch and a number for the others. Without the plugin nothing answers.

The version goes up only when an old plugin would misread a new declaration.
