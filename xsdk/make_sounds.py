#!/usr/bin/env python3
"""Writes the menu's sounds, sounds/*.wav (mono, 16 bits, 48 kHz), as C arrays for menu_sound.c."""
import array
import sys
import wave

# In the order of MenuSound (menu_sound.h), each with its level. Moving is heard over and over, so it's quieter.
SOUNDS = [("move", 0.5), ("select", 1.0), ("back", 1.0), ("system", 1.0)]


def samples(path, level):
	with wave.open(path) as file:
		if (file.getnchannels(), file.getsampwidth(), file.getframerate()) != (1, 2, 48000):
			sys.exit(path + ": not mono, 16 bits, 48 kHz")
		data = array.array("h", file.readframes(file.getnframes()))
	if sys.byteorder == "big":
		data.byteswap()
	return [int(value * level) for value in data]


def main(folder, output):
	with open(output, "w") as header:
		for name, level in SOUNDS:
			values = samples(f"{folder}/{name}.wav", level)
			header.write(f"static const int16_t sound_{name}[] = {{\n")
			for start in range(0, len(values), 16):
				header.write(",".join(map(str, values[start:start + 16])) + ",\n")
			header.write("};\n")


main(*sys.argv[1:])
