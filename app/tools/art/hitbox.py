"""Hitbox-Klassen der Autos: Zuordnung Auto -> Klasse, Masse aus BFConfig.h."""
import os
import re

CONFIG = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Source", "Blechfussball", "BFConfig.h")
# Nicht genannte Autos: octane.
CAR_CLASS = {"mammut": "merc", "bueffel": "dominus", "elch": "hybrid"}
FIELDS = ("length", "width", "height", "off_x", "off_z", "front_r", "front_x", "front_y", "rear_r", "rear_x", "rear_y", "floor")


def table():
    """{Name: (Index, Masse)} aus BFConfig::HitboxClasses."""
    text = open(CONFIG, encoding="latin-1").read()
    block = text.split("HitboxClasses[HitboxClassCount] = {")[1].split("};")[0]
    rows = {}
    for body, i, name in re.findall(r"\{([^}]*)\}, // (\d+) (\w+)", block):
        rows[name] = (int(i), dict(zip(FIELDS, (float(v.strip(" f")) for v in body.split(",")), strict=True)))
    return rows


def index(car_id):
    return table()[CAR_CLASS.get(car_id, "octane")][0]


def box(car_id):
    """Masse in Sichtlage: X ab Hitbox-Mitte, Z ab Boden."""
    h = table()[CAR_CLASS.get(car_id, "octane")][1]
    mid = h["off_z"] - h["floor"]
    return {"half": (h["length"] / 2, h["width"] / 2, h["height"] / 2), "mid_z": mid,
            "z": (mid - h["height"] / 2, mid + h["height"] / 2),
            "wheels": ((h["front_x"] - h["off_x"], h["front_r"]), (h["rear_x"] - h["off_x"], h["rear_r"]))}
