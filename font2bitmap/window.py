import tkinter as tk
from tkinter import filedialog
from tkinter import ttk
import numpy as np
from PIL import Image, ImageTk, ImageFont, ImageDraw

class Font2BitmapApp:
    def __init__(self, root):
        self.root = root
        self.root.title("Font2Bitmap")
        self.root.geometry("800x800")

        # Load File
        self.file_frame = ttk.LabelFrame(root, text="Load File")
        self.file_frame.pack(side=tk.TOP, fill=tk.X, padx=5, pady=5)
        self.file_button = ttk.Button(self.file_frame, text="Select Font File", command=self.select_file)
        self.file_button.pack(side=tk.LEFT, padx=5, pady=5)
        self.selected_file = tk.StringVar()
        self.file_label = ttk.Entry(self.file_frame, textvariable=self.selected_file, width=50)
        self.file_label.pack(side=tk.LEFT, padx=5, pady=5)

        # Bitmap Line Dimensions
        self.dimensions_frame = ttk.LabelFrame(root, text="Bitmap Dimensions")
        self.dimensions_frame.pack(side=tk.TOP, fill=tk.X, padx=5, pady=5)
        self.height_label = ttk.Label(self.dimensions_frame, text="Height:")
        self.height_label.pack(side=tk.LEFT, padx=5)
        self.height_value = tk.IntVar()
        self.height_entry = ttk.Entry(self.dimensions_frame, textvariable=self.height_value, width=10)
        self.height_entry.pack(side=tk.LEFT, padx=5)

        # Text Parameters
        self.sliders_frame = ttk.LabelFrame(root, text="Text Parameters")
        self.sliders_frame.pack(side=tk.TOP, fill=tk.X, padx=5, pady=5)
        self.font_size_label = ttk.Label(self.sliders_frame, text="Font Size")
        self.font_size_label.pack(side=tk.TOP, anchor="w", padx=5)
        self.font_size_value = tk.IntVar(value=12)
        self.font_size_slider = ttk.Scale(self.sliders_frame, from_=7, to=200, variable=self.font_size_value, orient=tk.HORIZONTAL, command=lambda v: f"Font Size: {int(float(v))}")
        self.font_size_slider.pack(side=tk.TOP, fill=tk.X, padx=5)


        self.threshold_label = ttk.Label(self.sliders_frame, text="Threshold:")
        self.threshold_label.pack(side=tk.TOP, anchor="w", padx=5)
        self.threshold_value = tk.IntVar(value=128)
        self.threshold_slider = ttk.Scale(self.sliders_frame, from_=0, to=255, variable=self.threshold_value, orient=tk.HORIZONTAL)
        self.threshold_slider.pack(side=tk.TOP, fill=tk.X, padx=5)

        # Bitmap
        self.image_frame = ttk.LabelFrame(root, text="Bitmap")
        self.image_frame.pack(side=tk.TOP, fill=tk.BOTH, expand=True, padx=5, pady=5)
        self.image_label = tk.Label(self.image_frame)
        self.image_label.pack(fill=tk.X, expand=True)

        # Char Pixels Size
        self.coordinates_frame = ttk.LabelFrame(root, text="Char Pixels Size")
        self.coordinates_frame.pack(side=tk.TOP, fill=tk.X, padx=5, pady=5)
        self.coordinates_value = tk.StringVar(value="X: 0, Y: 0")
        self.coordinates_label = ttk.Label(self.coordinates_frame, textvariable=self.coordinates_value)
        self.coordinates_label.pack(side=tk.LEFT, padx=5)

        # Scroll Chars
        self.scroll_frame = ttk.LabelFrame(root, text="Scroll Chars")
        self.scroll_frame.pack(side=tk.TOP, fill=tk.X, padx=5, pady=5)
        self.scroll_value = tk.IntVar(value=0)
        self.scroll_slider = ttk.Scale(self.scroll_frame, from_=0, to=100, variable=self.scroll_value, orient=tk.HORIZONTAL)
        self.scroll_slider.pack(side=tk.TOP, fill=tk.X, padx=5)

        # Output Format
        self.output_frame = ttk.LabelFrame(root, text="Output")
        self.output_frame.pack(side=tk.TOP, fill=tk.X, padx=5, pady=5)
        self.orientation_value = tk.StringVar(value="vertical")
        self.vertical_checkbox = ttk.Radiobutton(self.output_frame, text="Vertical", variable=self.orientation_value, value="vertical")
        self.vertical_checkbox.pack(side=tk.LEFT, padx=5)
        self.horizontal_checkbox = ttk.Radiobutton(self.output_frame, text="Horizontal", variable=self.orientation_value, value="horizontal")
        self.horizontal_checkbox.pack(side=tk.LEFT, padx=5)

        # Program Logs
        self.log_frame = ttk.LabelFrame(root, text="Program Logs")
        self.log_frame.pack(side=tk.TOP, fill=tk.BOTH, expand=True, padx=5, pady=5)
        self.log_text = tk.Text(self.log_frame, height=10, state=tk.DISABLED)
        self.log_text.pack(fill=tk.BOTH, expand=True, padx=5, pady=5)

        # Placeholder image buffer
        self.image_buffer = None

    def select_file(self):
        filename = filedialog.askopenfilename(title="Select a Font File")
        if filename:
            self.selected_file.set(filename)
            self.log_action(f"Selected font file: {filename}")

    def load_image_from_array(self, array):
        # Convert numpy array to binary image
        self.image_buffer = array
        pil_image = Image.fromarray((array * 255).astype(np.uint8), mode="RGB")
        H, W, C = array.shape

        if H <= 512:
            self.tk_image = ImageTk.PhotoImage(pil_image)
        else:
            self.tk_image = ImageTk.PhotoImage(pil_image.resize(((W * 512) // H, 512), resample=Image.Resampling.NEAREST)) #  .resize(((W * 512) // H, 512), resample=Image.Resampling.NEAREST)
        self.image_label.config(image=self.tk_image)

    def log_action(self, action):
        self.log_text.config(state=tk.NORMAL)
        self.log_text.insert(tk.END, action + "\n")
        self.log_text.config(state=tk.DISABLED)
        self.log_text.see(tk.END)


    def get_aspect_ratio(self):
    # Ensure the window is updated to get the latest dimensions
        self.root.update_idletasks()
        width = self.root.winfo_width()
        height = self.root.winfo_height()
        if height == 0:
            return 1.0
        return width / height


if __name__ == "__main__":

    def render(*args):
        pass


    root = tk.Tk()
    app = Font2BitmapApp(root)

    # Connect variables to the update function
    app.height_value.trace_add("write", render)
    app.font_size_value.trace_add("write", render)
    app.threshold_value.trace_add("write", render)
    app.scroll_value.trace_add("write", render)

    # Example usage with a numpy array
    dummy_array = np.random.randint(0, 256, (100, 100), dtype=np.uint8)
    app.load_image_from_array(dummy_array)

    root.mainloop()