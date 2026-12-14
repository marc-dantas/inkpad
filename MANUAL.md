# Inkpad Manual
This manual describes the controls and behavior in the current development version.

You may find this document useful.

## Getting started
Inkpad opens with one blank page and a control panel along the bottom of the window. Draw on the canvas with the left mouse button. The panel shows the current mode and stroke settings, lets you choose a color, and contains the page selector.
The window can be resized, with a minimum size of 640×480 pixels.

The coordinates of the pointer are shown in the upper-left corner, and the current page number appears near the lower-left of the canvas.

## Drawing modes
Choose a mode with its keyboard shortcut:
| Key | Mode | How to use it |
|---|---|---|
| `A` | Draw | Hold the left mouse button and drag to draw freehand. |
| `L` | Line | Press and drag from the line's starting point; release to finish. |
| `R` | Rectangle | Press and drag to define opposite corners; release to finish. |
| `C` | Circle | Press at the center, drag to set the radius, and release to finish. |
| `SPACE` | Text | Click where the text should begin, type, then press `Enter` to place it. |
| `X` | Erase | Move over an object to highlight it, then hold the left mouse button to erase it. |

### Draw mode smooth stroke
Draw mode smooths the stroke by slightly lagging behind the pointer.
Hold `S` and scroll the mouse wheel to change the smoothing amount.
A preview around the pointer indicates the setting.
The value can be reduced to zero for un-smoothed drawing.

### Text
In Text mode, click on the canvas and begin typing. Press `BACKSPACE` to remove the last character and `ENTER` to commit the text. If the text field is empty, a “Start typing...” prompt is shown. Press `Escape` to cancel the text operation. Text size follows the current stroke thickness.

### Canceling an operation
Press `ESC` to cancel an in-progress operation, such as placing text or drawing a shape.

## Stroke settings

### Thickness
Stroke thickness ranges from 1 to 40 pixels. Press:
| Key | Thickness       |
|-----|-----------------|
| `0` | Minimum (1 px)  |
| `1` | Default (8 px)  |
| `5` | Maximum (40 px) |

You can also hold left `ALT` and scroll the mouse wheel to adjust thickness. In Text mode this changes the font size.

### Color
Click a color swatch in the bottom panel to select it. The available colors are black, white, beige, red, orange, yellow, green, lime, sky blue, blue, and purple.
For quick color selection, hold `TAB` and scroll the mouse wheel.

## Pages
Each page has its own canvas and drawing history. Click a numbered page button in the panel to switch pages. Use `.` to move to the next page and `,` to move to the previous page. Navigation stops at the first and last page.
Click the `+` button to add a blank page. Right-click a page button to remove that page. At least one page is always kept.

## Quick tools
- **Quick line**: Hold left `SHIFT` to temporarily switch to Line mode; release it to return to the previous mode.
- **Quick erase**: Hold the right mouse button to temporarily switch to Erase mode. While holding it, use the left mouse button over objects to erase them. Release the right button to return to the previous mode.

- **Pan**: Hold the middle mouse button and drag over the canvas.
- **Zoom**: Hold left `CTRL` and scroll mouse wheel for zoom.

## Undo and redo
Undo or redo changes on the current page with:
- `CTRL` + `Z`: undo
- `CTRL` + `Y`: redo
Drawing, erasing, and clearing the canvas are tracked in the page's history.

## Panel and application controls
- `F11`: hide or show the bottom panel. The drawing shortcuts continue to work while the panel is hidden.
- `CTRL` + `X`: clear the current page.
- `CTRL` + `Q`: quit Inkpad.
