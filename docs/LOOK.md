# The look of your page, and how to hook it in

Everything in the pause menu's **VISE Plugins** list is a line some plugin added. There are two ways to have one.

| | Join Mod Settings | Draw your own page |
| --- | --- | --- |
| You write | A list of settings: JSON, Luau or C++ | A C++ plugin that draws and reads the buttons |
| It looks like | Every other Mod Settings page | Whatever you draw |
| Controller, mouse, saving, defaults | Done for you | Yours to do |
| Players need | Mod Settings | Only VISE |

Do one of them for a mod, not both, or it is in the list twice.

## Join Mod Settings

![A page made by Mod Settings](images/page.png)

You do not draw anything. This is the first row of that page, in `plugins/mod_settings/saved_outfits.json`:

```json
{ "kind": "switch", "key": "rename", "label": "Rename with any name", "default": true,
  "help": "On: type any name for a saved outfit. Off: pick one from the game's own list.",
  "restart": true }
```

What you decide:

| On the page | Comes from |
| --- | --- |
| The line in the list, and the title | `name` |
| The order of the rows | Their order in `rows` |
| Switch, slider or list with arrows | `kind`: `switch`, `number`, `list` |
| How far the slider goes | `low` and `high` |
| The text on the right | `help` |
| What "Reset to defaults" goes back to | `default` |
| "Applies after a restart", and "Restart needed" once it is changed | `restart` |
| A question on leaving the page, when a number was lowered | `lower_warning`, for a number that is risky to lower |

Colours, sizes and layout are the same for every mod, on purpose: players learn one page. There are no headings between
rows. The [README](../README.md#for-developers-add-your-mod) has the steps for each language, [FORMAT.md](FORMAT.md) every field.

## Draw your own page

![Realistic Traffic & Ped Density draws its own page](images/own-look.png)

*Realistic Traffic & Ped Density has a page of its own. It is not made with Mod Settings and is by another author;
it is here to show what a plugin can draw.*

[`examples/own_page.cpp`](../examples/own_page.cpp) is a small plugin in that style, with one switch and one slider. It
needs only VISE's SDK. Copy it and start from there: the colours and sizes are at its top. These are the parts:

1. **Add your line.** Call `register_pause_entry` with `flags` 0. VISE puts it in VISE Plugins.
2. **Open.** In `on_select`, call `set_pause_page_active(line, true)` and return 1.
3. **Keep the pause menu quiet.** Return 1 from `on_command`, or the menu behind your page reacts to the same buttons.
4. **Draw.** `register_hud` calls you every frame, also while the game is paused. Draw the whole page each time with
   `draw_rect`, `draw_rect_gradient` and `draw_text_px`.
5. **Read the buttons** in that same callback. VISE does not pass them on. `src/input.hpp` reads keyboard, mouse and controllers.
6. **Go back** with `return_to_pause_entry(line)`: the player is in the list again.

What went wrong for others, so it need not for you:

- Ticks and scripts do not run while the game is paused. Do nothing there that the page waits for.
- The button that opened the page is still down in the first frame. Ignore it until it is up.
- Go back when the Back button is **up** again. Otherwise the list closes with the same press.
- The menu can close while your page is open. A tick means the game is running: close your page there.
- Size things by `viewport_height`, and try a wide screen.

## Change the look of Mod Settings itself

It is MIT, so you may. The drawing is in [`src/page.hpp`](../src/page.hpp): `Layout` has the sizes, the colours are under
"drawing", `line` draws a row and `paint` the rest. You do not need the game to see it:

```powershell
.\build.cmd ..\vise-src out
```

```powershell
python tests\picture.py out\page.txt out\page.png
```

A changed version answers the same mods as this one, so a player can have only one of them.
