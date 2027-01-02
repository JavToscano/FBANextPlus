# 0011: Wheels, guns and dials

## Problem

147 games have analog controls, which do nothing yet: steering wheels and pedals (OutRun, Chase H.Q.), flight sticks
(After Burner), guns (Operation Wolf) and dials (Arkanoid).

## Cause

`input_open()` only connects inputs of type `BIT_DIGITAL` (`xsdk/input.cpp:137`).

## What to do

Connect `BIT_ANALOG_REL` and `BIT_ANALOG_ABS` inputs, by the names the drivers give them. First list the names and kinds
in use: they decide the table below.

| Control | Controller |
|---|---|
| Wheel, flight stick | Left stick, with a dead zone |
| Accelerator, brake | Right and left trigger, analog |
| Gun | Left stick moves the sight, right trigger fires |
| Dial, trackball | Left stick, faster the further it's pushed |

- These inputs are 16 bits wide. Write them through `pShortVal`, and not as the byte `pVal`.
- FBANext's own, in `src/burner/xbox` as of commit `5e304ad`, shows the scale drivers expect.
- Gun games need a sight on screen. Check whether `burn_gun` already draws it.
- In games with a wheel, the left stick no longer acts as the D-pad.

## What was connected

155 games have analog inputs with the ROMs tried, all of them `BIT_ANALOG_REL`, and every one is connected:

| Code | Names | Controller |
|---|---|---|
| `x-axis`, `y-axis` | Steering, Left/Right, Up/Down, Stick, Bank, Moving | Left stick, all the way is 0x600 |
| `x-axis`, `y-axis`, `mouse x-axis` | Gun, Crosshair, Target, Paddle, Trackball | Left stick, all the way is 0x400 a frame |
| `z-axis` | Throttle | Right trigger pushes, left trigger pulls |
| `z-axis` | Turn, Dial, Bat Swing | Right stick, sideways |
| `fire 1`, `fire 2` | Accelerate, Brake, Left, Right | Right and left trigger |

`mouse button 1` and `2` are A or RT, and B or LT. Digital pedals are on the triggers too, and so is a gun's trigger.

The sight is `burn_gun`'s, which draws it in the gun games.

Analog variables 32 bits wide are now 16 bits, as writing 16 bits to one set its high half on the console.

How far each control goes hasn't been tried on a console.

## Done when

- [x] Every analog input of the 147 games is connected, or listed here with the reason.
- [ ] `outrun`, `chasehq`, `aburner2`, `opwolf` and `arkanoid` can be played on a console.
- [ ] Games without analog controls work as before.
- [x] The README's controls mention them.
