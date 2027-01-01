#ifndef FBA_INPUT_H
#define FBA_INPUT_H

// Takes the active driver's inputs and sets its DIP switches to their defaults.
void input_open();
// Reads the controllers into the game's inputs. False once a player presses both sticks in.
bool input_read();

#endif
