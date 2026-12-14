#!/usr/bin/env python3
"""benchmarks/apps/pygame_py/main.py - Python 3 Pygame (SDL2) split-pane window benchmark."""

import os
import sys

os.environ["PYGAME_HIDE_SUPPORT_PROMPT"] = "1"
import pygame

def main():
    frames = int(sys.argv[1]) if len(sys.argv) >= 2 and int(sys.argv[1]) > 0 else 1
    pygame.init()
    screen = pygame.display.set_mode((800, 520))
    pygame.display.set_caption("Pygame benchmark")

    for _ in range(frames):
        screen.fill((17, 17, 19))
        pygame.draw.rect(screen, (24, 24, 27), (0, 0, 220, 520))
        for i in range(12):
            col = (45, 45, 50) if i == 0 else (30, 30, 34)
            pygame.draw.rect(screen, col, (12, 16 + i * 36, 196, 28))
        pygame.draw.rect(screen, (20, 20, 23), (236, 16, 548, 488))
        pygame.display.flip()

    pygame.quit()
    print(f"PYGAME_PY_BENCH_OK {frames}")

if __name__ == "__main__":
    main()
