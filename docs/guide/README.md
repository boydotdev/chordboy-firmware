# Will’s ChordBoy 0.5 field guide

Open `index.html`, or `dist/chordboy-guide.html` for one offline file with the
captures, pixel font and note data embedded. Neither connects to a device or
loads network resources. Print produces only the one-page landscape reminder.

The guide is newly written. The permitted older guide was read for visual and
behavioral requirements only; none of its HTML, scripts, font binary, screenshots
or musical data was copied. The font is rebuilt from the audited bitmap glyphs
in `assets/chordboy/font.json`. `notes.c` links the new 0.5 chord core to generate
all 16 qualities × 8 voicings. The complete reference is generated from MANUAL.md.

```sh
# From the repository root; build/gen must exist from a device build.
./tools/render_chordboy.sh
python3 -m venv /tmp/chordboy-guide-env
/tmp/chordboy-guide-env/bin/pip install -r docs/guide/requirements.txt
/tmp/chordboy-guide-env/bin/python docs/guide/build.py
```

Edit `template.html` and `../MANUAL.md`, then rebuild. `index.html`, `assets/`
and `dist/` are generated and committed for direct offline use. Source captures
are in `design/chordboy/`, made by the composed firmware and simulated LCD.
They are controlled fixtures, not photographs of physical hardware.
