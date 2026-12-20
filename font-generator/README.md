# Font generator

Makes a firmware font (`firmware/lib/fonts/fontN.cpp`) from a TTF/OTF font, and shows how it looks on the 7-segment display.

```bash
pip install -r requirements.txt
python -m fontgen ../fonts/MyFont.ttf --name 3 --preview preview.png   # command line
python -m fontgen.gui                                                    # window
python -m unittest discover -s tests -t .                                # tests
```

Options, the data format and how to add a font to the firmware: main README, section 8.
