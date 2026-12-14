#!/usr/bin/env python3
"""benchmarks/apps/pyqt6_py/main.py - Real PyQt6 (Qt 6) split-pane desktop window benchmark."""

import sys
from PyQt6.QtCore import Qt, QTimer
from PyQt6.QtWidgets import (
    QApplication,
    QListWidget,
    QMainWindow,
    QPlainTextEdit,
    QSplitter,
)

def main():
    frames = int(sys.argv[1]) if len(sys.argv) >= 2 and int(sys.argv[1]) > 0 else 1
    app = QApplication([sys.argv[0]])

    win = QMainWindow()
    win.setWindowTitle("PyQt6 benchmark")
    win.resize(800, 520)

    splitter = QSplitter(Qt.Orientation.Horizontal)
    sidebar = QListWidget()
    for i in range(12):
        sidebar.addItem(f"Document {i + 1:02d}.md")
    sidebar.setCurrentRow(0)

    editor = QPlainTextEdit()
    editor.setPlainText("PyQt6 desktop GUI benchmark payload\n")

    splitter.addWidget(sidebar)
    splitter.addWidget(editor)
    splitter.setSizes([220, 580])
    win.setCentralWidget(splitter)
    win.show()

    app.processEvents()
    for _ in range(frames):
        win.repaint()
        app.processEvents()

    win.close()
    app.quit()
    print(f"PYQT6_BENCH_OK {frames}")

if __name__ == "__main__":
    main()
