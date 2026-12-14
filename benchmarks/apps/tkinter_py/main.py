#!/usr/bin/env python3
"""benchmarks/apps/tkinter_py/main.py - Python 3 Tkinter split-pane desktop window benchmark."""

import sys
import tkinter as tk

def main():
    frames = int(sys.argv[1]) if len(sys.argv) >= 2 and int(sys.argv[1]) > 0 else 1
    root = tk.Tk()
    root.title("Tkinter benchmark")
    root.geometry("800x520")

    paned = tk.PanedWindow(root, orient=tk.HORIZONTAL)
    paned.pack(fill=tk.BOTH, expand=True)

    lb = tk.Listbox(paned, width=28)
    for i in range(12):
        lb.insert(tk.END, f"Document {i + 1:02d}.md")
    paned.add(lb)

    tv = tk.Text(paned)
    tv.insert("1.0", "Tkinter Python GUI benchmark payload\n")
    paned.add(tv)

    for _ in range(frames):
        root.update_idletasks()
        root.update()

    root.destroy()
    print(f"TKINTER_PY_BENCH_OK {frames}")

if __name__ == "__main__":
    main()
