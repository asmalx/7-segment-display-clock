import window
import font_transform

import tkinter as tk
import traceback
#  .resize(((W * 512) // H, 512), resample=Image.Resampling.NEAREST)
ASCII_CHARS='!"#$%&\'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`abcdefghijklmnopqrstuvwxyz{|}~'


def render(*args):
    # get params
    try:
        H= app.height_value.get()
        font_path = app.selected_file.get()
        size = app.font_size_value.get()
        thresh = app.threshold_value.get()

        app.log_action(f"Font-size: {size}, threshold: {thresh}")

        h, w = app.image_frame.winfo_height(), app.image_frame.winfo_width()

        print(h, w)


        bitmaps = [font_transform.render_char(c, font_path, size, 0, H) > thresh for c in ASCII_CHARS]
        
        # pack to one image
        rendered_image = font_transform.pack_bitmaps(bitmaps, w)
    
        app.load_image_from_array(rendered_image)

    except Exception as e:
        error_message = f"Error: {e}\nTraceback:\n{traceback.format_exc()}"
        app.log_action(error_message)
        

if __name__ == "__main__":

    root = tk.Tk()
    app = window.Font2BitmapApp(root)

    # Connect variables to the update function
    app.height_value.trace_add("write", render)
    app.font_size_value.trace_add("write", render)
    app.threshold_value.trace_add("write", render)
    app.scroll_value.trace_add("write", render)


    root.mainloop()