# Font generator

Makes a firmware font (`firmware/lib/fonts/fontN.cpp`) from a TTF/OTF font, and shows how it looks on the 7-segment display.

Setup: `make setup` in the repository root (all tools), or only for this folder:

```bash
python3 -m venv .venv && . .venv/bin/activate
pip install -r requirements.txt          # the window also needs Tkinter (e.g. sudo apt install python3-tk)
```

Run (in this folder):

| Command | Does |
|---|---|
| `python main.py` | Window: live preview, sliders, Fit size, Export C++ |
| `python main.py ../fonts/MyFont.ttf --name 3 --preview p.png` | Command line: writes `firmware/lib/fonts/font3.cpp` and a preview |
| `python main.py --help` | All options |
| `python -m unittest discover -s tests -t .` | Tests |
| `coverage run -m unittest discover -s tests -t . && coverage report` | Tests with coverage (fails below 95 %) |

From the repository root: `make font FONT=fonts/MyFont.ttf ARGS="--name 3"`, `make font-window`, `make fontgen-test`.

Options, the data format and how to add a font to the firmware: main README, section 8.
