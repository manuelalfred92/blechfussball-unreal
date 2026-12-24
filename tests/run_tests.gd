extends SceneTree
## Headless-Tests für die reine Spiellogik.
## Aufruf: godot --headless --path blechfussball --script res://tests/run_tests.gd

const Cfg = preload("res://src/config.gd")
const CarSim = preload("res://src/sim/car_sim.gd")
const BallSim = preload("res://src/sim/ball_sim.gd")
const BoostPads = preload("res://src/sim/boost_pads.gd")
const GameSim = preload("res://src/sim/game_sim.gd")
const Lobby = preload("res://src/net/lobby.gd")
const BotAI = preload("res://src/sim/bot_ai.gd")
const TrainingSim = preload("res://src/sim/training_sim.gd")

var passed := 0
var failed := 0
var failures: Array = []


func check(cond: bool, label: String) -> void:
	if cond:
		passed += 1
	else:
		failed += 1
		failures.append(label)
		print("FAIL: ", label)


func near(a: float, b: float, tol: float = 0.01) -> bool:
	return absf(a - b) <= tol


func _initialize() -> void:
	test_lobby()
	test_boost_pads()
	test_ball_physics()
	test_car_physics()
	test_match_rules()
	test_goals()
	test_boost_and_pads()
	test_demolition()
	test_snapshot_and_input()
	test_full_match_flow()
	test_bot_ai()
	test_training()
	print("")
	print("ERGEBNIS: %d bestanden, %d fehlgeschlagen" % [passed, failed])
	if failed > 0:
		print("Fehlgeschlagene Prüfungen:")
		for f in failures:
			print("  - ", f)
	quit(0 if failed == 0 else 1)


# ---------------------------------------------------------------- Lobby

func test_lobby() -> void:
	var lb := Lobby.new()
	lb.format = 2
	check(lb.add_host("Host"), "Host kann Lobby eröffnen")
	check(lb.capacity() == 4, "2v2 hat 4 Plätze")
	check(not lb.can_start(), "Start nicht möglich mit 1 Spieler")
	var r1 := lb.add_player(2, "Alice")
	var r2 := lb.add_player(3, "Bob")
	var r3 := lb.add_player(4, "Cara")
	check(r1.ok and r2.ok and r3.ok, "Drei Clients können beitreten")
	check(lb.players.size() == 4, "2v2-Lobby voll mit 4 Spielern")
	check(lb.team_count("blue") == 2 and lb.team_count("orange") == 2, "Teams gleichmäßig verteilt")
	var r4 := lb.add_player(5, "Dave")
	check(not r4.ok, "Fünfter Spieler wird bei 2v2 abgelehnt")
	var dup := lb.add_player(6, "host")
	check(not dup.ok, "Doppelter Name (Groß/Klein) wird abgelehnt")
	check(not lb.can_start(), "Start scheitert, solange Clients nicht bereit sind")
	lb.set_ready(2, true)
	lb.set_ready(3, true)
	lb.set_ready(4, true)
	check(lb.can_start(), "Start möglich bei vollem 2v2 und allen bereit")
	# Teamwechsel in einer Lobby mit freiem Platz setzt Bereitschaft zurück
	var lt := Lobby.new()
	lt.format = 2
	lt.add_host("Host")
	lt.add_player(2, "Alice")
	lt.set_ready(2, true)
	var sw := lt.switch_team(2)
	check(sw, "Teamwechsel bei freiem Platz möglich")
	check(lt.players[2].team == "blue", "Spieler wechselt ins andere Team")
	check(not lt.players[2].ready, "Teamwechsel setzt Bereitschaft zurück")
	check(lt.team_count("orange") == 0, "Altes Team hat einen Platz frei")
	# In lb sind beide Teams voll: kein Wechsel möglich
	check(not lb.switch_team(2), "Teamwechsel in volle Teams wird abgelehnt")
	check(lb.can_start(), "Start bleibt in voller bereiter Lobby möglich")
	# Formatwechsel
	var f3 := lb.set_format(3)
	check(f3.ok, "Formatwechsel 2v2 -> 3v3 möglich")
	check(not lb.can_start(), "3v3 nicht startbar mit 4 Spielern")
	check(not lb.players[3].ready, "Formatwechsel setzt Bereitschaft zurück")
	lb.set_ready(3, true)
	lb.set_ready(4, true)
	# 4 Spieler in 1v1 verhindern
	var f1 := lb.set_format(1)
	check(not f1.ok, "Formatwechsel auf 1v1 mit 4 Spielern wird abgelehnt")
	check(lb.format == 3, "Format bleibt bei abgelehntem Wechsel unverändert")
	# Kick / Entfernen
	lb.remove_player(4)
	check(lb.players.size() == 3, "Spieler kann entfernt werden")
	lb.remove_player(lb.host_id)
	check(lb.players.has(lb.host_id), "Host kann nicht entfernt werden")
	# Roster-Slots
	var slots := lb.slot_assignment()
	check(slots[lb.host_id] == 0, "Host erhält Slot 0")
	var roster := lb.roster()
	check(roster.size() == 3, "Roster enthält alle Spieler")
	# Sanitizing
	check(Lobby.sanitize_name("  Test  ") == "Test", "Name wird getrimmt")
	check(Lobby.sanitize_name("") == "", "Leerer Name ungültig")
	check(Lobby.sanitize_name("abcdefghijklmnopqrstuvwxyz").length() == 20, "Name auf 20 Zeichen begrenzt")
	# Startbedingung 1v1
	var l1 := Lobby.new()
	l1.format = 1
	l1.add_host("H")
	l1.add_player(2, "Gegner")
	check(not l1.can_start(), "1v1 mit unbereitem Gegner nicht startbar")
	l1.set_ready(2, true)
	check(l1.can_start(), "1v1 startbar mit 2 bereiten Spielern")


# ---------------------------------------------------------------- Pads

func test_boost_pads() -> void:
	var pads := BoostPads.new()
	check(pads.count_big() == 6, "6 große Boost-Pads")
	check(pads.count_small() == 28, "28 kleine Boost-Pads")
	check(pads.pads.size() == 34, "34 Pads insgesamt")
	var symmetric := true
	for pad in pads.pads:
		var p: Vector3 = pad.pos
		var found := false
		for other in pads.pads:
			if other.big == pad.big and near(other.pos.x, -p.x) and near(other.pos.z, -p.z):
				found = true
				break
		if not found:
			symmetric = false
	check(symmetric, "Pad-Anordnung rotationssymmetrisch")
	var inside := true
	for pad in pads.pads:
		if absf(pad.pos.x) > Cfg.FIELD_HALF_LENGTH - 2.0 or absf(pad.pos.z) > Cfg.FIELD_HALF_WIDTH - 2.0:
			inside = false
	check(inside, "Alle Pads innerhalb des Spielfelds")
	# Kein Pad überlappt ein anderes
	var overlap := false
	for i in range(pads.pads.size()):
		for j in range(i + 1, pads.pads.size()):
			if pads.pads[i].pos.distance_to(pads.pads[j].pos) < 3.0:
				overlap = true
	check(not overlap, "Keine überlappenden Pads")
	# Respawn
	for pad in pads.pads:
		pad.active = false
		pad.timer = Cfg.PAD_SMALL_RESPAWN
	pads.step(Cfg.PAD_SMALL_RESPAWN + 0.1)
	var all_active := true
	for pad in pads.pads:
		if not pad.active:
			all_active = false
	check(all_active, "Pads erscheinen nach Ablauf des Timers wieder")


# ---------------------------------------------------------------- Ball

func test_ball_physics() -> void:
	var b := BallSim.new()
	b.pos = Vector3(0, 5.0, 0)
	b.vel = Vector3(0, 0, 0)
	var ev: Array = []
	for i in range(600):
		b.step(1.0 / 60.0, ev)
	check(near(b.pos.y, Cfg.BALL_RADIUS, 0.05), "Ball fällt auf den Boden und bleibt dort")
	check(absf(b.vel.y) < 1.0, "Ball springt am Boden nicht endlos")

	b.reset()
	b.vel = Vector3(0, 0, 40.0)
	for i in range(90):
		b.step(1.0 / 60.0, [])
	check(b.pos.z <= Cfg.FIELD_HALF_WIDTH - Cfg.BALL_RADIUS + 0.01, "Ball prallt an der Seitenwand ab")
	check(b.vel.z < 0.0 or absf(b.vel.z) < 1.0, "Seitenwand reflektiert Geschwindigkeit")

	b.reset()
	b.vel = Vector3(0, 0, 200.0)
	b.step(1.0 / 60.0, [])
	check(b.vel.length() <= Cfg.BALL_MAX_SPEED + 0.01, "Ballgeschwindigkeit wird begrenzt")

	b.reset()
	b.vel = Vector3(0, 120.0, 0)
	for i in range(30):
		b.step(1.0 / 60.0, [])
	check(b.pos.y <= Cfg.FIELD_HEIGHT - Cfg.BALL_RADIUS + 0.01, "Ball bleibt unter der Decke")

	# Ball fliegt durch die Toröffnung (Mitte)
	b.reset()
	b.pos = Vector3(49.0, 1.5, 0.0)
	b.vel = Vector3(20.0, 0, 0)
	for i in range(20):
		b.step(1.0 / 60.0, [])
	check(b.pos.x > Cfg.FIELD_HALF_LENGTH, "Ball gelangt durch die Toröffnung ins Tor")
	check(b.pos.x <= Cfg.FIELD_HALF_LENGTH + Cfg.GOAL_DEPTH - Cfg.BALL_RADIUS + 0.01, "Ball wird vom Tornetz gestoppt")

	# Ball außerhalb der Toröffnung prallt an der Endwand ab
	b.reset()
	b.pos = Vector3(47.0, 1.5, 12.0)
	b.vel = Vector3(20.0, 0, 0)
	for i in range(20):
		b.step(1.0 / 60.0, [])
	check(b.pos.x <= Cfg.FIELD_HALF_LENGTH - Cfg.BALL_RADIUS + 0.01, "Ball prallt neben dem Tor an der Wand ab")
	check(b.vel.x < 0.0, "Wandreflexion neben dem Tor")

	# Ball oberhalb der Latte prallt an der Endwand ab
	b.reset()
	b.pos = Vector3(47.0, 7.0, 0.0)
	b.vel = Vector3(20.0, 0, 0)
	for i in range(10):
		b.step(1.0 / 60.0, [])
	check(b.pos.x <= Cfg.FIELD_HALF_LENGTH - Cfg.BALL_RADIUS + 0.01, "Ball über der Torlatte prallt ab")


# ---------------------------------------------------------------- Auto

func test_car_physics() -> void:
	var ev: Array = []
	var c := CarSim.new()
	c.slot = 0
	c.team = 0
	c.reset(Vector3(-30, Cfg.CAR_GROUND_Y, 0), 0.0)

	# Gas
	for i in range(60):
		c.step(1.0 / 60.0, {"throttle": 1.0}, ev)
	check(c.pos.x > -30.0 + 3.0, "Fahrzeug beschleunigt vorwärts")
	check(c.speed() <= Cfg.CAR_MAX_SPEED + 0.01, "Normale Höchstgeschwindigkeit begrenzt")

	# Rückwärts
	c.reset(Vector3(-30, Cfg.CAR_GROUND_Y, 0), 0.0)
	for i in range(60):
		c.step(1.0 / 60.0, {"throttle": -1.0}, ev)
	check(c.vel.x < -1.0, "Fahrzeug fährt rückwärts")

	# Lenken
	c.reset(Vector3(-30, Cfg.CAR_GROUND_Y, 0), 0.0)
	for i in range(30):
		c.step(1.0 / 60.0, {"throttle": 1.0}, ev)
	for i in range(30):
		c.step(1.0 / 60.0, {"throttle": 1.0, "steer": 1.0}, ev)
	check(absf(c.yaw) > 0.2, "Lenken ändert die Fahrtrichtung")

	# Boost: Verbrauch und höhere Geschwindigkeit (seitlich versetzt, damit kein Ballkontakt stört)
	c.reset(Vector3(-30, Cfg.CAR_GROUND_Y, 20.0), 0.0)
	check(near(c.boost, Cfg.BOOST_START), "Start-Boost beträgt 33")
	c.boost = 100.0
	for i in range(90):
		c.step(1.0 / 60.0, {"throttle": 1.0, "boost": true}, ev)
	check(c.boost < 100.0 and c.boost > 0.0, "Boost wird verbraucht")
	check(c.speed() > Cfg.CAR_MAX_SPEED, "Boost erhöht die Höchstgeschwindigkeit")
	check(c.speed() <= Cfg.CAR_BOOST_MAX_SPEED + 0.01, "Boost-Höchstgeschwindigkeit begrenzt")
	check(c.supersonic, "Überschall wird erkannt")

	# Boost leer
	c.reset(Vector3(-30, Cfg.CAR_GROUND_Y, 0), 0.0)
	c.boost = 0.0
	for i in range(10):
		c.step(1.0 / 60.0, {"throttle": 0.0, "boost": true}, ev)
	check(near(c.boost, 0.0), "Ohne Boost kein Verbrauch unter 0")

	# Sprung
	c.reset(Vector3(-30, Cfg.CAR_GROUND_Y, 0), 0.0)
	c.step(1.0 / 60.0, {"jump": true}, ev)
	check(not c.on_ground, "Sprung hebt das Fahrzeug ab")
	check(c.vel.y > 5.0, "Sprung erzeugt Aufwärtsgeschwindigkeit")
	# Doppelsprung
	c.step(1.0 / 60.0, {"jump": false}, ev)
	c.step(1.0 / 60.0, {"jump": true}, ev)
	check(not c.can_double_jump, "Doppelsprung wird verbraucht")
	check(c.vel.y > 0.0, "Doppelsprung gibt erneut Auftrieb")
	# kein dritter Sprung
	var vy_before := c.vel.y
	c.step(1.0 / 60.0, {"jump": false}, ev)
	c.step(1.0 / 60.0, {"jump": true}, ev)
	check(c.vel.y < vy_before, "Kein dritter Sprung in der Luft")

	# Gerichteter Flip
	c.reset(Vector3(-30, Cfg.CAR_GROUND_Y, 0), 0.0)
	c.step(1.0 / 60.0, {"jump": true}, ev)
	c.step(1.0 / 60.0, {"jump": false}, ev)
	var vx_before := c.vel.x
	c.step(1.0 / 60.0, {"jump": true, "throttle": 1.0}, ev)
	check(c.vel.x > vx_before + 8.0, "Frontflip beschleunigt nach vorn")
	check(not c.can_double_jump, "Flip verbraucht Doppelsprung")

	# Landung
	c.reset(Vector3(-30, Cfg.CAR_GROUND_Y, 0), 0.0)
	c.step(1.0 / 60.0, {"jump": true}, ev)
	for i in range(120):
		c.step(1.0 / 60.0, {"jump": false}, ev)
	check(c.on_ground, "Fahrzeug landet wieder")
	check(near(c.pos.y, Cfg.CAR_GROUND_Y, 0.01), "Fahrzeug bleibt auf dem Boden")

	# Powerslide: geringere Seitenhaftung
	var a := CarSim.new()
	a.reset(Vector3(0, Cfg.CAR_GROUND_Y, 0), 0.0)
	a.vel = Vector3(10.0, 0.0, 8.0)
	a.step(1.0 / 60.0, {"drift": true}, ev)
	var lat_drift := absf(a.vel.z)
	var b := CarSim.new()
	b.reset(Vector3(0, Cfg.CAR_GROUND_Y, 0), 0.0)
	b.vel = Vector3(10.0, 0.0, 8.0)
	b.step(1.0 / 60.0, {"drift": false}, ev)
	check(lat_drift > absf(b.vel.z), "Powerslide erhält mehr Quergeschwindigkeit")

	# Luftkontrolle dreht das Fahrzeug
	c.reset(Vector3(-30, Cfg.CAR_GROUND_Y, 0), 0.0)
	c.step(1.0 / 60.0, {"jump": true}, ev)
	c.step(1.0 / 60.0, {"jump": false}, ev)
	var yaw_before := c.yaw
	for i in range(20):
		c.step(1.0 / 60.0, {"steer": 1.0}, ev)
	check(absf(c.yaw - yaw_before) > 0.3, "Luftsteuerung ändert den Yaw")


# ---------------------------------------------------------------- Match

func _playing_sim(team_size: int) -> GameSim:
	var gs := GameSim.new()
	var names: Array = []
	for i in range(team_size * 2):
		names.append("P%d" % i)
	gs.setup(team_size, names)
	gs.start()
	for i in range(int(Cfg.COUNTDOWN_TIME * 60.0) + 2):
		gs.step(1.0 / 60.0, {})
	return gs


func test_match_rules() -> void:
	for ts in [1, 2, 3, 4]:
		var gs := GameSim.new()
		var names: Array = []
		for i in range(ts * 2):
			names.append("P%d" % i)
		gs.setup(ts, names)
		gs.start()
		check(gs.player_count() == ts * 2, "Format %dv%d hat %d Fahrzeuge" % [ts, ts, ts * 2])
		check(gs.state == Cfg.STATE_COUNTDOWN, "Start beginnt mit Countdown (%dv%d)" % [ts, ts])
		# Anstoßpositionen symmetrisch
		var sym := true
		for slot in range(ts):
			var blue: CarSim = gs.cars[slot]
			var orange: CarSim = gs.cars[slot + ts]
			if not near(blue.pos.x, -orange.pos.x) or not near(blue.pos.z, -orange.pos.z):
				sym = false
			if not near(blue.boost, Cfg.BOOST_START):
				sym = false
		check(sym, "Anstoßpositionen symmetrisch (%dv%d)" % [ts, ts])
		check(gs.ball.pos.is_equal_approx(Vector3(0, Cfg.BALL_RADIUS, 0)), "Ball startet im Mittelpunkt (%dv%d)" % [ts, ts])

	# Countdown sperrt Fahrzeuge
	var gs2 := GameSim.new()
	gs2.setup(1, ["A", "B"])
	gs2.start()
	var start_pos: Vector3 = gs2.cars[0].pos
	for i in range(60):
		gs2.step(1.0 / 60.0, {0: {"throttle": 1.0}})
	check(gs2.cars[0].pos.is_equal_approx(start_pos), "Während des Countdowns sind Fahrzeuge gesperrt")
	check(gs2.state == Cfg.STATE_COUNTDOWN, "Countdown läuft noch")
	for i in range(130):
		gs2.step(1.0 / 60.0, {})
	check(gs2.state == Cfg.STATE_PLAYING, "Nach 3 Sekunden beginnt das Spiel")

	# Timer läuft
	var before: float = gs2.time_left
	gs2.step(1.0 / 60.0, {})
	check(gs2.time_left < before, "Spielzeit läuft herunter")

	# Reguläres Ende bei nicht ausgeglichenem Stand
	var gs3 := _playing_sim(1)
	gs3.score = [2, 1]
	gs3.time_left = 0.01
	var ev := gs3.step(1.0 / 60.0, {})
	check(gs3.state == Cfg.STATE_ENDED, "Spiel endet nach Ablauf der Zeit bei Vorsprung")
	check(gs3.winner == Cfg.TEAM_BLUE, "Führendes Team gewinnt")
	check(ev.any(func(e): return e.type == "end"), "Ende-Ereignis wird gemeldet")

	# Gleichstand -> Verlängerung
	var gs4 := _playing_sim(1)
	gs4.score = [1, 1]
	gs4.time_left = 0.01
	var ev4 := gs4.step(1.0 / 60.0, {})
	check(gs4.overtime, "Gleichstand bei Zeitende führt zur Verlängerung")
	check(gs4.state == Cfg.STATE_COUNTDOWN, "Verlängerung beginnt mit Countdown")
	check(ev4.any(func(e): return e.type == "overtime"), "Verlängerung wird gemeldet")
	check(near(gs4.time_left, 0.0), "Verlängerung hat keine reguläre Restzeit")
	check(gs4.ball.pos.is_equal_approx(Vector3(0, Cfg.BALL_RADIUS, 0)), "Ball wird für Verlängerung zurückgesetzt")

	# Zeit läuft ab, während der Ball in der Luft ist
	var gs5 := _playing_sim(1)
	gs5.score = [0, 1]
	gs5.time_left = 0.01
	gs5.ball.pos = Vector3(0, 8.0, 0)
	gs5.ball.vel = Vector3(0, 0.0, 0)
	gs5.step(1.0 / 60.0, {})
	check(gs5.state == Cfg.STATE_PLAYING, "Spiel läuft weiter, solange der Ball in der Luft ist")
	check(gs5.time_expired, "Abgelaufene Zeit wird vorgemerkt")
	for i in range(180):
		gs5.step(1.0 / 60.0, {})
		if gs5.state != Cfg.STATE_PLAYING:
			break
	check(gs5.state == Cfg.STATE_ENDED, "Spiel endet, sobald der Ball den Boden berührt")
	check(gs5.winner == Cfg.TEAM_ORANGE, "Führendes Team gewinnt nach Bodentreffer")


func test_goals() -> void:
	# Vollständiger Ballübertrift zählt
	var gs := _playing_sim(1)
	gs.ball.pos = Vector3(Cfg.FIELD_HALF_LENGTH + 1.2, 1.0, 0.0)
	gs.ball.vel = Vector3(4.0, 0.0, 0.0)
	var ev := gs.step(1.0 / 60.0, {})
	check(gs.score[0] == 1 and gs.score[1] == 0, "Blau erzielt Tor im orangefarbenen Tor")
	check(gs.state == Cfg.STATE_GOAL_PAUSE, "Nach Tor folgt Torpause")
	check(ev.any(func(e): return e.type == "goal"), "Tor-Ereignis wird gemeldet")
	check(gs.last_goal.get("team", -1) == Cfg.TEAM_BLUE, "Tor wird dem richtigen Team zugerechnet")

	# Berührung der Torlinie zählt nicht
	var gs2 := _playing_sim(1)
	gs2.ball.pos = Vector3(Cfg.FIELD_HALF_LENGTH + 0.5, 1.0, 0.0)
	gs2.ball.vel = Vector3.ZERO
	gs2.step(1.0 / 60.0, {})
	check(gs2.score[0] == 0, "Ball teilweise auf der Torlinie zählt nicht")

	# Pfosten-/Wandkontakt neben dem Tor zählt nicht
	var gs3 := _playing_sim(1)
	gs3.ball.pos = Vector3(Cfg.FIELD_HALF_LENGTH - 1.2, 1.0, Cfg.GOAL_HALF_WIDTH + 1.0)
	gs3.ball.vel = Vector3(15.0, 0.0, 0.0)
	for i in range(10):
		gs3.step(1.0 / 60.0, {})
	check(gs3.score[0] == 0, "Kontakt neben dem Tor (Pfostenbereich) zählt nicht")
	check(gs3.ball.pos.x < Cfg.FIELD_HALF_LENGTH, "Ball wird neben dem Tor abgewehrt")

	# Oberhalb der Latte zählt nicht
	var gs4 := _playing_sim(1)
	gs4.ball.pos = Vector3(Cfg.FIELD_HALF_LENGTH - 1.5, Cfg.GOAL_HEIGHT + 1.5, 0.0)
	gs4.ball.vel = Vector3(15.0, 0.0, 0.0)
	for i in range(10):
		gs4.step(1.0 / 60.0, {})
	check(gs4.score[0] == 0, "Ball über der Torlatte zählt nicht")

	# Eigenes Tor zählt für Gegner
	var gs5 := _playing_sim(1)
	gs5.ball.pos = Vector3(-Cfg.FIELD_HALF_LENGTH - 1.2, 1.0, 0.0)
	gs5.ball.vel = Vector3(-4.0, 0.0, 0.0)
	gs5.last_touch_slot = 0  # blauer Spieler lenkt ins eigene Tor
	gs5.last_touch_team = Cfg.TEAM_BLUE
	gs5.step(1.0 / 60.0, {})
	check(gs5.score[1] == 1, "Eigenes Tor zählt für das gegnerische Team")
	check(gs5.last_goal.get("own_goal", false), "Eigenes Tor wird als solches markiert")
	check(gs5.stats[0].goals == 0, "Eigenes Tor zählt nicht als eigenes Tor in der Statistik")

	# Kein doppeltes Tor für denselben Spielzug
	var gs6 := _playing_sim(1)
	gs6.ball.pos = Vector3(Cfg.FIELD_HALF_LENGTH + 1.2, 1.0, 0.0)
	gs6.ball.vel = Vector3(10.0, 0.0, 0.0)
	gs6.step(1.0 / 60.0, {})
	var score_after: int = int(gs6.score[0])
	for i in range(20):
		gs6.step(1.0 / 60.0, {})
	check(gs6.score[0] == score_after, "Derselbe Spielzug zählt nur einmal")

	# Torpause -> Anstoß mit erhaltenem Spielstand
	var gs7 := _playing_sim(1)
	gs7.ball.pos = Vector3(Cfg.FIELD_HALF_LENGTH + 1.2, 1.0, 0.0)
	gs7.ball.vel = Vector3(4.0, 0.0, 0.0)
	gs7.step(1.0 / 60.0, {})
	check(gs7.state == Cfg.STATE_GOAL_PAUSE, "Torpause aktiv")
	for i in range(int(Cfg.GOAL_PAUSE_TIME * 60.0) + 3):
		gs7.step(1.0 / 60.0, {})
	check(gs7.state == Cfg.STATE_COUNTDOWN, "Nach Torpause folgt Anstoß-Countdown")
	check(gs7.score[0] == 1, "Spielstand bleibt nach Tor erhalten")
	check(gs7.ball.pos.is_equal_approx(Vector3(0, Cfg.BALL_RADIUS, 0)), "Ball wird nach Tor zurückgesetzt")

	# Golden Goal: Tor in Verlängerung beendet das Match
	var gs8 := _playing_sim(1)
	gs8.score = [2, 2]
	gs8.overtime = true
	gs8.ball.pos = Vector3(-Cfg.FIELD_HALF_LENGTH - 1.2, 1.0, 0.0)
	gs8.ball.vel = Vector3(-4.0, 0.0, 0.0)
	gs8.step(1.0 / 60.0, {})
	check(gs8.score[1] == 3, "Tor in Verlängerung zählt")
	check(gs8.state == Cfg.STATE_GOAL_PAUSE, "Torpause vor Matchende")
	for i in range(int(Cfg.GOAL_PAUSE_TIME * 60.0) + 3):
		gs8.step(1.0 / 60.0, {})
	check(gs8.state == Cfg.STATE_ENDED, "Golden Goal beendet das Match nach der Torpause")
	check(gs8.winner == Cfg.TEAM_ORANGE, "Torschütze in Verlängerung gewinnt")


func test_boost_and_pads() -> void:
	var gs := _playing_sim(1)
	var car: CarSim = gs.cars[0]
	car.boost = 0.0
	# kleines Pad
	var small_pad: Dictionary = {}
	for pad in gs.pads.pads:
		if not pad.big:
			small_pad = pad
			break
	car.pos = Vector3(small_pad.pos.x, Cfg.CAR_GROUND_Y, small_pad.pos.z)
	car.vel = Vector3.ZERO
	gs.step(1.0 / 60.0, {})
	check(near(car.boost, Cfg.PAD_SMALL_AMOUNT), "Kleines Pad gibt 12 Boost")
	check(not small_pad.active, "Kleines Pad ist nach Aufnahme deaktiviert")
	check(near(small_pad.timer, Cfg.PAD_SMALL_RESPAWN), "Kleines Pad hat 4 s Respawn-Zeit")
	# Ein deaktiviertes Pad kann nicht erneut aufgenommen werden
	car.boost = 0.0
	gs.step(1.0 / 60.0, {})
	check(near(car.boost, 0.0), "Deaktiviertes Pad gibt keinen Boost")
	# Fahrzeug vom Pad wegfahren, damit das Pad nicht sofort wieder aufgenommen wird
	car.pos = Vector3(-5.0, Cfg.CAR_GROUND_Y, 5.0)
	car.vel = Vector3.ZERO
	# Respawn
	for i in range(int(Cfg.PAD_SMALL_RESPAWN * 60.0) + 5):
		gs.step(1.0 / 60.0, {})
	check(small_pad.active, "Kleines Pad erscheint nach 4 s wieder")

	# großes Pad füllt auf 100
	var car2: CarSim = gs.cars[0]
	car2.boost = 10.0
	var big_pad: Dictionary = {}
	for pad in gs.pads.pads:
		if pad.big:
			big_pad = pad
			break
	car2.pos = Vector3(big_pad.pos.x, Cfg.CAR_GROUND_Y, big_pad.pos.z)
	car2.vel = Vector3.ZERO
	gs.step(1.0 / 60.0, {})
	check(near(car2.boost, Cfg.BOOST_MAX), "Großes Pad füllt Boost auf 100")
	check(not big_pad.active, "Großes Pad ist deaktiviert")
	check(near(big_pad.timer, Cfg.PAD_BIG_RESPAWN), "Großes Pad hat 10 s Respawn-Zeit")

	# Boost wird nie über 100 aufgeladen
	car2.boost = 95.0
	var small2: Dictionary = {}
	for pad in gs.pads.pads:
		if not pad.big and pad.active:
			small2 = pad
			break
	car2.pos = Vector3(small2.pos.x, Cfg.CAR_GROUND_Y, small2.pos.z)
	car2.vel = Vector3.ZERO
	gs.step(1.0 / 60.0, {})
	check(car2.boost <= Cfg.BOOST_MAX + 0.001, "Boost überschreitet 100 nicht")


func test_demolition() -> void:
	var gs := _playing_sim(1)
	var attacker: CarSim = gs.cars[0]
	var victim: CarSim = gs.cars[1]
	attacker.pos = Vector3(0, Cfg.CAR_GROUND_Y, 0)
	attacker.vel = Vector3(40.0, 0.0, 0.0)
	attacker.supersonic = true
	victim.pos = Vector3(2.0, Cfg.CAR_GROUND_Y, 0)
	victim.vel = Vector3.ZERO
	var ev := gs.step(1.0 / 60.0, {})
	check(victim.respawn_timer > 0.0, "Überschall-Treffer demoliert den Gegner")
	check(ev.any(func(e): return e.type == "demolition"), "Demolition wird gemeldet")
	# Kein Treffer gegen Teammitglieder
	var gs2 := _playing_sim(2)
	var a: CarSim = gs2.cars[0]
	var b: CarSim = gs2.cars[1]
	a.pos = Vector3(0, Cfg.CAR_GROUND_Y, 0)
	a.vel = Vector3(40.0, 0.0, 0.0)
	a.supersonic = true
	b.pos = Vector3(2.0, Cfg.CAR_GROUND_Y, 0)
	b.vel = Vector3.ZERO
	gs2.step(1.0 / 60.0, {})
	check(b.respawn_timer <= 0.0, "Keine Demolition gegen eigene Teammitglieder")
	# Leichte Berührung ohne Überschall demoliert nicht
	var gs3 := _playing_sim(1)
	var a3: CarSim = gs3.cars[0]
	var b3: CarSim = gs3.cars[1]
	a3.pos = Vector3(0, Cfg.CAR_GROUND_Y, 0)
	a3.vel = Vector3(12.0, 0.0, 0.0)
	a3.supersonic = false
	b3.pos = Vector3(2.0, Cfg.CAR_GROUND_Y, 0)
	b3.vel = Vector3.ZERO
	gs3.step(1.0 / 60.0, {})
	check(b3.respawn_timer <= 0.0, "Leichte Berührung demoliert nicht")
	# Respawn nach 3 Sekunden
	var gs4 := _playing_sim(1)
	var victim4: CarSim = gs4.cars[1]
	victim4.respawn_timer = 0.05
	for i in range(10):
		gs4.step(1.0 / 60.0, {})
	check(victim4.respawn_timer <= 0.0, "Fahrzeug erscheint nach Respawn-Zeit wieder")
	check(victim4.pos.x > 0.0, "Orange erscheint in der eigenen Hälfte")
	check(victim4.active, "Fahrzeug ist nach Respawn aktiv")


func test_snapshot_and_input() -> void:
	var gs := _playing_sim(2)
	var snap := gs.to_snapshot()
	check(snap.has("st") and snap.has("b") and snap.has("c") and snap.has("p"), "Snapshot enthält Spielzustand")
	check(snap.c.size() == 4, "Snapshot enthält alle Fahrzeuge")
	check(snap.b.size() == 6, "Snapshot enthält Ballposition und -geschwindigkeit")
	check(snap.p.size() == 34, "Snapshot enthält Pad-Zustände")
	check(snap.st == Cfg.STATE_PLAYING, "Snapshot enthält Matchzustand")

	var clean := GameSim.sanitize_input({"throttle": 5.0, "steer": -9.0, "jump": 1, "boost": 1, "drift": 0, "air_roll": 3.0})
	check(near(clean.throttle, 1.0) and near(clean.steer, -1.0), "Eingaben werden auf gültige Bereiche begrenzt")
	check(clean.jump == true and clean.boost == true and clean.drift == false, "Boolesche Eingaben werden übernommen")
	check(near(clean.air_roll, 1.0), "Air-Roll-Eingabe wird begrenzt")
	var empty := GameSim.sanitize_input({})
	check(near(empty.throttle, 0.0) and near(empty.steer, 0.0) and empty.jump == false, "Leere Eingabe ist neutral")
	# Unbekannte Slots werden ignoriert
	var gs2 := _playing_sim(1)
	var before: Vector3 = gs2.cars[0].pos
	gs2.step(1.0 / 60.0, {99: {"throttle": 1.0}})
	check(gs2.cars[0].pos.is_equal_approx(before), "Eingaben für unbekannte Slots werden ignoriert")


func test_bot_ai() -> void:
	# 1v1: Blau steht still, Orange wird von einem Bot gesteuert
	var gs := GameSim.new()
	gs.setup(1, ["Mensch", "Bot"])
	gs.start()
	var bot = BotAI.new()
	bot.setup(1, Cfg.TEAM_ORANGE, 1)
	for i in range(int(Cfg.COUNTDOWN_TIME * 60.0) + 2):
		gs.step(1.0 / 60.0, {})
	var start_pos: Vector3 = gs.cars[1].pos
	var touched := false
	var moved := false
	for i in range(360):
		var inputs := {0: {"throttle": 0.0}}
		inputs[1] = bot.think(1.0 / 60.0, gs, gs.cars[1])
		var ev: Array = gs.step(1.0 / 60.0, inputs)
		if ev.any(func(e): return e.type == "hit" and int(e.slot) == 1):
			touched = true
		if gs.cars[1].pos.distance_to(start_pos) > 2.0:
			moved = true
	check(moved, "Bot fährt los")
	check(touched, "Bot erreicht den Ball und trifft ihn")
	check(gs.cars[1].pos.x >= -Cfg.FIELD_HALF_LENGTH and gs.cars[1].pos.x <= Cfg.FIELD_HALF_LENGTH, "Bot bleibt im Spielfeld")
	check(gs.cars[1].pos.z >= -Cfg.FIELD_HALF_WIDTH and gs.cars[1].pos.z <= Cfg.FIELD_HALF_WIDTH, "Bot bleibt in der Breite im Spielfeld")
	# Inaktiver Bot liefert neutrale Eingabe
	var gs2 := GameSim.new()
	gs2.setup(1, ["A", "B"])
	gs2.start()
	var bot2 = BotAI.new()
	bot2.setup(1, Cfg.TEAM_ORANGE, 0)
	gs2.cars[1].active = false
	var inp: Dictionary = bot2.think(1.0 / 60.0, gs2, gs2.cars[1])
	check(near(float(inp.throttle), 0.0) and inp.jump == false and inp.boost == false, "Inaktiver Bot liefert neutrale Eingabe")
	# 2v2: alle Bots bewegen sich
	var gs3 := GameSim.new()
	gs3.setup(2, ["M1", "B1", "B2", "B3"])
	gs3.start()
	var b1 = BotAI.new()
	b1.setup(1, Cfg.TEAM_BLUE, 1)
	var b2 = BotAI.new()
	b2.setup(2, Cfg.TEAM_ORANGE, 1)
	var b3 = BotAI.new()
	b3.setup(3, Cfg.TEAM_ORANGE, 1)
	for i in range(int(Cfg.COUNTDOWN_TIME * 60.0) + 2):
		gs3.step(1.0 / 60.0, {})
	var p1: Vector3 = gs3.cars[1].pos
	var p2: Vector3 = gs3.cars[2].pos
	var p3: Vector3 = gs3.cars[3].pos
	for i in range(180):
		var inputs3 := {0: {"throttle": 0.0}}
		inputs3[1] = b1.think(1.0 / 60.0, gs3, gs3.cars[1])
		inputs3[2] = b2.think(1.0 / 60.0, gs3, gs3.cars[2])
		inputs3[3] = b3.think(1.0 / 60.0, gs3, gs3.cars[3])
		gs3.step(1.0 / 60.0, inputs3)
	check(gs3.cars[1].pos.distance_to(p1) > 1.0, "Bot 1 (Blau) bewegt sich im 2v2")
	check(gs3.cars[2].pos.distance_to(p2) > 1.0, "Bot 2 (Orange) bewegt sich im 2v2")
	check(gs3.cars[3].pos.distance_to(p3) > 1.0, "Bot 3 (Orange) bewegt sich im 2v2")
	# Eingaben des Bots sind gültig
	var clean := GameSim.sanitize_input(bot.think(1.0 / 60.0, gs, gs.cars[1]))
	check(clean.throttle >= -1.0 and clean.throttle <= 1.0 and clean.steer >= -1.0 and clean.steer <= 1.0, "Bot-Eingaben liegen in gültigen Bereichen")


func test_training() -> void:
	# Freies Training
	var tr := TrainingSim.new()
	tr.setup("free")
	check(tr.mode_title() == "FREIES TRAINING", "Training: Modus Freies Training")
	for i in range(60):
		tr.step(1.0 / 60.0, {"throttle": 1.0})
	check(tr.car.pos.x > -30.0 + 2.0, "Training: Fahrzeug fährt")
	check(tr.car.boost <= Cfg.BOOST_MAX, "Training: Boost bleibt begrenzt")
	tr.ball.pos = Vector3(Cfg.FIELD_HALF_LENGTH + 1.2, 1.0, 0.0)
	tr.ball.vel = Vector3(4.0, 0.0, 0.0)
	tr.step(1.0 / 60.0, {})
	check(tr.goals == 1, "Training: Tor wird gezählt")
	for i in range(90):
		tr.step(1.0 / 60.0, {})
	check(tr.ball.pos.is_equal_approx(Vector3(0.0, Cfg.BALL_RADIUS, 0.0)), "Training: Ball kehrt nach Tor in die Mitte zurück")
	tr.ball.pos = Vector3(20.0, 3.0, 10.0)
	tr.ball.vel = Vector3(5.0, 0.0, 0.0)
	tr.new_ball()
	check(tr.ball.pos.is_equal_approx(Vector3(0.0, Cfg.BALL_RADIUS, 0.0)), "Training: R setzt Ball in die Mitte")
	tr.reset_car()
	check(near(tr.car.pos.x, -30.0), "Training: T setzt Fahrzeug zurück")
	# Schusstraining
	var tr2 := TrainingSim.new()
	tr2.setup("shots")
	tr2.new_ball()
	check(tr2.ball.pos.x >= 6.0 and tr2.ball.pos.x <= 36.0 and absf(tr2.ball.pos.z) <= 18.0, "Schusstraining: Ball erscheint im Schussbereich")
	tr2.ball.pos = Vector3(Cfg.FIELD_HALF_LENGTH + 1.2, 1.0, 0.0)
	tr2.ball.vel = Vector3(4.0, 0.0, 0.0)
	tr2.step(1.0 / 60.0, {})
	check(tr2.goals == 1 and tr2.attempts == 1 and tr2.streak == 1, "Schusstraining: Tor zählt als Versuch und Serie")
	for i in range(90):
		tr2.step(1.0 / 60.0, {})
	check(tr2.ball.pos.x >= 6.0 and tr2.ball.pos.x <= 36.0, "Schusstraining: neuer Ball nach Tor")
	tr2.ball.pos = Vector3(10.0, Cfg.BALL_RADIUS, 0.0)
	tr2.ball.vel = Vector3.ZERO
	for i in range(220):
		tr2.step(1.0 / 60.0, {})
	check(tr2.attempts >= 2 and tr2.streak == 0, "Schusstraining: liegender Ball zählt als Fehlversuch")
	# Flankentraining
	var tr3 := TrainingSim.new()
	tr3.setup("aerial")
	tr3.new_ball()
	check(tr3.mode_title() == "FLANKENTRAINING", "Training: Modus Flankentraining")
	check(tr3.ball.pos.y >= 6.0, "Flankentraining: Ball startet in der Luft")


func test_full_match_flow() -> void:
	# 1v1: Blau spielt mit Gas und Boost, Ball wird per Treffer ins Tor geschoben
	var gs := _playing_sim(1)
	var car: CarSim = gs.cars[0]
	# Gegnerischen Wagen aus dem Schussweg nehmen (kein KI-Verhalten im Test)
	gs.cars[1].pos = Vector3(35.0, Cfg.CAR_GROUND_Y, 25.0)
	# Fahrzeug direkt hinter dem Ball platzieren und beschleunigen lassen
	car.pos = Vector3(-6.0, Cfg.CAR_GROUND_Y, 0.0)
	car.vel = Vector3(25.0, 0.0, 0.0)
	car.boost = 100.0
	var scored := false
	for i in range(600):
		var ev := gs.step(1.0 / 60.0, {0: {"throttle": 1.0, "boost": true}})
		if ev.any(func(e): return e.type == "goal"):
			scored = true
			break
	check(scored, "Fahrzeug kann den Ball im Spiel ins Tor befördern")
	check(gs.score[0] >= 1, "Spielstand erhöht sich nach Treffer")
	# Match bis zum Ende durchlaufen lassen (Torpause, Anstoß, Zeit)
	for i in range(int((Cfg.GOAL_PAUSE_TIME + Cfg.COUNTDOWN_TIME + 1.0) * 60.0)):
		gs.step(1.0 / 60.0, {})
	check(gs.state == Cfg.STATE_PLAYING or gs.state == Cfg.STATE_GOAL_PAUSE, "Spiel läuft nach Tor und Anstoß weiter")
	gs.time_left = 0.02
	for i in range(10):
		gs.step(1.0 / 60.0, {})
	check(gs.state == Cfg.STATE_ENDED, "Match endet regulär nach Ablauf der Zeit")
	check(gs.winner == Cfg.TEAM_BLUE, "Sieger steht fest")
