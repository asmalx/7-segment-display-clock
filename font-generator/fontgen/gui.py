"""Window with a live preview: python -m fontgen.gui

Choose a font file, set the size, threshold and sample text, and see the
glyphs and the sample on the 7-segment display. Export writes the C++ file,
as the command line does.
"""
import tkinter as tk
import traceback
from tkinter import filedialog, ttk

from PIL import ImageTk

from . import cli, display, encode, glyphs


class FontGeneratorApp:
    def __init__(self, root: tk.Tk):
        self.root = root
        root.title("Font generator")

        self.path = tk.StringVar()
        self.height = tk.IntVar(value=33)
        self.size = tk.IntVar(value=40)
        self.threshold = tk.IntVar(value=128)
        self.sample = tk.StringVar(value="12:34")
        self.name = tk.StringVar(value="3")
        self.status = tk.StringVar(value="Choose a font file.")

        top = ttk.Frame(root, padding=6)
        top.pack(fill=tk.X)
        ttk.Button(top, text="Font file...", command=self.choose).pack(side=tk.LEFT)
        ttk.Entry(top, textvariable=self.path, width=60).pack(side=tk.LEFT, padx=6, fill=tk.X, expand=True)

        controls = ttk.Frame(root, padding=6)
        controls.pack(fill=tk.X)
        for label, var, low, high in (("Size", self.size, 6, 200), ("Threshold", self.threshold, 0, 255)):
            ttk.Label(controls, text=label).pack(side=tk.LEFT)
            tk.Scale(controls, variable=var, from_=low, to=high, orient=tk.HORIZONTAL, length=200).pack(side=tk.LEFT)
        ttk.Label(controls, text="Height").pack(side=tk.LEFT)
        ttk.Spinbox(controls, textvariable=self.height, from_=8, to=display.HEIGHT, width=4).pack(side=tk.LEFT)
        ttk.Button(controls, text="Fit size", command=self.fit).pack(side=tk.LEFT, padx=6)

        line = ttk.Frame(root, padding=6)
        line.pack(fill=tk.X)
        ttk.Label(line, text="Sample").pack(side=tk.LEFT)
        ttk.Entry(line, textvariable=self.sample, width=16).pack(side=tk.LEFT, padx=6)
        ttk.Label(line, text="Font number").pack(side=tk.LEFT)
        ttk.Entry(line, textvariable=self.name, width=4).pack(side=tk.LEFT, padx=6)
        ttk.Button(line, text="Export C++...", command=self.export).pack(side=tk.LEFT)

        self.display_label = ttk.Label(root)
        self.display_label.pack(padx=6, pady=6)
        self.sheet_label = ttk.Label(root)
        self.sheet_label.pack(padx=6, pady=6)
        ttk.Label(root, textvariable=self.status, padding=6).pack(fill=tk.X)

        for var in (self.size, self.threshold, self.height, self.sample):
            var.trace_add("write", lambda *_: self.update())

    def choose(self):
        path = filedialog.askopenfilename(title="Font file", filetypes=[("Fonts", "*.ttf *.otf"), ("All", "*")])
        if path:
            self.path.set(path)
            self.fit()

    def fit(self):
        if not self.path.get():
            return
        try:
            self.size.set(glyphs.fit_size(self.path.get(), glyphs.CHARS, self.height.get()))
        except Exception as e:
            self.status.set(f"Error: {e}")

    def bitmaps(self):
        font = glyphs.load_font(self.path.get(), self.size.get())
        return font, glyphs.render_font(font, self.height.get(), self.threshold.get())

    def update(self):
        if not self.path.get():
            return
        try:
            font, bitmaps = self.bitmaps()
            by_char = dict(zip(glyphs.CHARS, bitmaps))
            panel = display.render_display(display.to_segments(display.centered_text(by_char, self.sample.get(), 4)),
                                           cell=(10, 19), pad=6)
            self.display_image = ImageTk.PhotoImage(panel)
            self.display_label.config(image=self.display_image)
            self.sheet_image = ImageTk.PhotoImage(display.glyph_sheet(bitmaps, max_width=480, scale=2))
            self.sheet_label.config(image=self.sheet_image)
            nbytes = sum(len(encode.encode_glyph(b)) for b in bitmaps)
            cut = glyphs.cut_glyphs(font, glyphs.CHARS, self.height.get())
            self.status.set(f"{nbytes} bytes of flash" + (f"; cut: {''.join(cut)}" if cut else ""))
        except Exception as e:  # show the problem, keep the window
            self.status.set(f"Error: {e}")
            traceback.print_exc()

    def export(self):
        try:
            name, height = self.name.get(), self.height.get()
            if not self.path.get():
                raise ValueError("choose a font file first")
            if not name.isdigit():
                raise ValueError("the font number must be a number")
            error = cli.height_error(name, height)
            if error:
                raise ValueError(error)
            default = cli.FONTS_DIR / f"font{name}.cpp"
            path = filedialog.asksaveasfilename(initialdir=default.parent, initialfile=default.name,
                                                defaultextension=".cpp")
            if path:
                _, bitmaps = self.bitmaps()
                source = f"size {self.size.get()}, threshold {self.threshold.get()}"
                with open(path, "w") as f:
                    f.write(encode.generate_cpp(name, bitmaps, height, source))
                self.status.set(f"Wrote {path}")
        except Exception as e:
            self.status.set(f"Error: {e}")


def run():
    root = tk.Tk()
    FontGeneratorApp(root)
    root.mainloop()


if __name__ == "__main__":
    run()
