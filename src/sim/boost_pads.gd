extends RefCounted
## Boost-Pads an den dokumentierten Rocket-League-Positionen (RLBot Wiki / RLGym):
## 6 große Pads (100 Boost, 10 s) und 28 kleine Pads (12 Boost, 4 s).
## Koordinaten: RL (x lateral, y Länge) → Spiel (X = y/100, Z = x/100).

const Cfg = preload("res://src/config.gd")

var pads: Array = []


func _init() -> void:
	build()


func _add(x: float, z: float, big: bool) -> void:
	pads.append({"pos": Vector3(x, 0.0, z), "big": big, "active": true, "timer": 0.0})


func build() -> void:
	pads.clear()

	# 6 große Pads: 4 Ecken (±3072, ±4096) und 2 an den Seitenlinien (±3584, 0) in uu
	_add(-40.96, -30.72, true)
	_add(-40.96, 30.72, true)
	_add(0.0, -35.84, true)
	_add(0.0, 35.84, true)
	_add(40.96, -30.72, true)
	_add(40.96, 30.72, true)

	# 28 kleine Pads (RL-Positionen in uu, umgerechnet in Meter)
	var small := [
		[-42.4, 0.0], [-41.84, -17.92], [-41.84, 17.92],
		[-33.08, -9.4], [-33.08, 9.4], [-28.16, 0.0],
		[-24.84, -35.84], [-24.84, 35.84], [-23.0, -17.88], [-23.0, 17.88],
		[-10.36, -20.48], [-10.36, 20.48], [-10.24, 0.0],
		[0.0, -10.24], [0.0, 10.24],
		[10.24, 0.0], [10.36, -20.48], [10.36, 20.48],
		[23.0, -17.88], [23.0, 17.88], [24.84, -35.84], [24.84, 35.84],
		[28.16, 0.0], [33.08, -9.4], [33.08, 9.4],
		[41.84, -17.92], [41.84, 17.92], [42.4, 0.0],
	]
	for p in small:
		_add(p[0], p[1], false)


func reset_all() -> void:
	for pad in pads:
		pad.active = true
		pad.timer = 0.0


func step(dt: float) -> void:
	for pad in pads:
		if not pad.active:
			pad.timer = float(pad.timer) - dt
			if pad.timer <= 0.0:
				pad.timer = 0.0
				pad.active = true


func count_big() -> int:
	var n := 0
	for pad in pads:
		if pad.big:
			n += 1
	return n


func count_small() -> int:
	var n := 0
	for pad in pads:
		if not pad.big:
			n += 1
	return n
