"""Prepare approved, existing promo effects for the Windows embedded sample library."""
import array
import json
import sys
import wave
from pathlib import Path

root = Path(__file__).resolve().parents[1]
source = root / "promo" / "samples_v2"
dest = root / "resources" / "samples"
dest.mkdir(parents=True, exist_ok=True)

for item in json.loads((source / "manifest.json").read_text(encoding="utf-8"))["samples"]:
    filename = item["file_name"]
    with wave.open(str(source / filename), "rb") as stream:
        channels, sample_rate = stream.getnchannels(), stream.getframerate()
        assert channels == 2 and sample_rate == 48000 and stream.getsampwidth() == 2, filename
        start = round(stream.getnframes() * item["a"])
        end = round(stream.getnframes() * item["b"])
        stream.setpos(start)
        data = array.array("h")
        data.frombytes(stream.readframes(end - start))
    if sys.byteorder != "little":
        data.byteswap()
    # Keep the prepared peak level and apply a short fade at each crop boundary.
    fade = min(round(0.003 * sample_rate), (end - start) // 2)
    for frame in range(fade):
        gain = frame / (fade - 1)
        for ch in range(channels):
            left = frame * channels + ch
            right = (end - start - frame - 1) * channels + ch
            data[left] = round(data[left] * gain)
            data[right] = round(data[right] * gain)
    if sys.byteorder != "little":
        data.byteswap()
    with wave.open(str(dest / filename), "wb") as stream:
        stream.setparams((channels, 2, sample_rate, 0, "NONE", "not compressed"))
        stream.writeframes(data.tobytes())
    print(f"{filename}: {(end-start)/sample_rate:.3f} s")
