"""Font generator entry point.

    python main.py                       the window (live preview, export)
    python main.py FONT [options]        the command line; --help for the options

The same as python -m fontgen.gui and python -m fontgen.
"""
import sys

if __name__ == "__main__":
    if len(sys.argv) > 1:
        from fontgen.cli import main
        sys.exit(main())
    from fontgen.gui import run
    run()
