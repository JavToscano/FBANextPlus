#!/usr/bin/env python3
"""Writes the languages built in, lang/*.txt, as C arrays for lang.cpp."""
import sys
from pathlib import Path


def main(folder, output):
	files = sorted(Path(folder).glob("*.txt"))
	if not files:
		sys.exit(folder + ": no languages")
	with open(output, "w") as header:
		for number, path in enumerate(files):
			data = path.read_bytes()
			data.decode("utf-8")
			header.write(f"static const unsigned char language_{number}[] = {{\n")
			for start in range(0, len(data), 20):
				header.write(",".join(map(str, data[start:start + 20])) + ",\n")
			header.write("};\n")
		header.write("static const struct {\n\tconst char *code;\n\tconst unsigned char *text;\n\tunsigned size;\n")
		header.write("} built_in[] = {\n")
		for number, path in enumerate(files):
			header.write(f'\t{{ "{path.stem}", language_{number}, sizeof language_{number} }},\n')
		header.write("};\n")


main(*sys.argv[1:])
