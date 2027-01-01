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

## Done when

- [ ] Every analog input of the 147 games is connected, or listed here with the reason.
- [ ] `outrun`, `chasehq`, `aburner2`, `opwolf` and `arkanoid` can be played on a console.
- [ ] Games without analog controls work as before.
- [ ] The README's controls mention them.
