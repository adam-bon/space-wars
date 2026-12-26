"""Makes title@2x.png, the main menu's background for version 2.0: the original
menu picture without the choices under the title, which the game draws itself.

Usage: python3 art/make_title.py   (needs numpy and Pillow)
"""
import numpy as np
from PIL import Image
from metal import IMAGES

menu = np.asarray(Image.open(IMAGES / "menu@2x.png").convert("RGB")).copy()
menu[600:] = np.asarray(Image.open(IMAGES / "background@2x.png").convert("RGB"))[600:]
Image.fromarray(menu).save(IMAGES / "title@2x.png")
