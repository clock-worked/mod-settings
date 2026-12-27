# Start here: add your mod to Mod Settings

Your mod gets a line in the pause menu's **VISE Plugins** list, and a page with its settings. You draw nothing.

Your mod does **not** depend on Mod Settings. Players without it can still use your mod; they only miss the page.

## 1. Pick one way

| Your mod | Copy this | Start from |
| --- | --- | --- |
| Reads its settings from a `.txt`, `.ini` or `.cfg` | Nothing. No code | `examples/settings_file/` |
| Is a Luau script | `scripts/lib/mod_settings.luau`, into your mod | `examples/luau_mod.luau` |
| Is a C++ plugin | The two files in `sdk/cpp/`, into your project | `examples/cpp_mod.cpp` |

If your mod already has a text file, take the first way, whatever it is written in.

## 2. Change it to your mod

- `id`: unique among mods, and never change it later. The player's values are saved under it.
- `name`: the line in the list. Keep it short.
- One row for each setting: a `switch`, a `list` or a `number`.

For a settings file: `file` is your text file, `needs` is a file that shows your mod is installed. Ship the `.json` as
`plugins/mod_settings/<id>.json`.

## 3. Say what is special

- Your mod reads a setting only when the game starts: `restart = true`, in C++ `.needs_restart()` after it.
- Lowering a number can lose something: `lower_warning`, the text of a question the player must say yes to.

When to read the values at the start:

| | |
| --- | --- |
| Settings file | Any time. It is your own file |
| Luau | In `settings.ready(function() ... end)`. While the script loads, `get` can still give an older value |
| C++ | With `get`, after `start(host)` |

## 4. Try it

1. Install Mod Settings and your mod, and start the game.
2. If your line is not in **VISE Plugins**, look for `mod-settings` in `vise.log`: it names the row and what is wrong.
3. Change every setting, restart, and look if your mod uses the new values.
4. Take Mod Settings out and start again: your mod must still work.

## 5. Release it

Do not put `mod-settings.asi` in your download: players would get old versions of it. On your page you can write:

> Optional: install [Mod Settings](https://github.com/clock-worked/mod-settings) to change the settings in the pause menu.

More: every field is in [FORMAT.md](FORMAT.md). What the page shows, or how to draw your own: [LOOK.md](LOOK.md).
