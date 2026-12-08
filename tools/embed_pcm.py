"""Embed mono, signed 16-bit WAV files for allocation-free playback in the DSP."""
import pathlib
import re
import sys
import wave


def read_roots(folder):
    path = folder / "roots.tsv"
    if not path.is_file():
        return {}
    roots = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        fields = line.partition("#")[0].split()
        if fields:
            name, midi = fields
            roots[name] = float(midi)
    return roots


def generate(bank, folder, output):
    paths = sorted(folder.rglob("*.wav"), key=lambda path: path.stem)
    if len({path.stem for path in paths}) != len(paths):
        raise ValueError("Duplicate PCM sample names")
    roots = read_roots(folder)
    escapes = [f"\\{value:03o}" for value in range(256)]
    entries = []
    with output.open("w", encoding="ascii") as out:
        out.write('#include "dsp/PcmBank.h"\nnamespace svar {\n')
        for index, path in enumerate(paths):
            if not re.fullmatch(r"[A-Za-z0-9_.-]+", path.stem):
                raise ValueError(f"Unsafe PCM sample name {path.stem}")
            with wave.open(str(path), "rb") as source:
                if source.getnchannels() != 1 or source.getsampwidth() != 2 or source.getnframes() < 2:
                    raise ValueError(f"{path}: expected mono 16-bit PCM")
                frames, rate = source.getnframes(), source.getframerate()
                payload = source.readframes(frames)
            if len(payload) != frames * 2:
                raise ValueError(f"{path}: truncated WAV")
            # Fixed-size chunks stay below MSVC's string literal limit. The
            # parser sees strings instead of millions of initializer nodes.
            out.write(f"static constexpr char data{index}[][4097] = {{\n")
            for start in range(0, len(payload), 4096):
                chunk = payload[start:start + 4096]
                for line in range(0, len(chunk), 96):
                    literal = "".join(escapes[value] for value in chunk[line:line + 96])
                    out.write(f'"{literal}"\n')
                out.write(",\n")
            out.write("};\n")
            root = roots.pop(path.stem, -1.0)
            entries.append(f'{{"{path.stem}",data{index},{frames},{rate},{root:.6f}f}}')
        if roots:
            raise ValueError(f"PCM metadata references missing samples: {sorted(roots)}")
        if entries:
            out.write("static constexpr PcmClip clips[] = {\n" + ",\n".join(entries) + "\n};\n")
        clips = "clips" if entries else "nullptr"
        out.write(f"const PcmBank {bank}Bank = {{{clips},{len(entries)}}};\n}}\n")


if __name__ == "__main__":
    bank_name, folder_name, out_name = sys.argv[1:]
    generate(bank_name, pathlib.Path(folder_name), pathlib.Path(out_name))
