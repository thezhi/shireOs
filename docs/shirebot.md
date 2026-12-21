# ShireBot guide

ShireBot (SE-B1) is a tethered camera ROV for inspecting cage nets and fish. It is built from widely used open ROV parts (see [hardware/shirebot](../hardware/shirebot)):

* the flight controller runs the open-source **ArduSub** autopilot;
* a companion computer streams **ShireCam** video;
* ShireOS provides the **topside**: gamepad driving, telemetry, an inspection log and cage reports.

## 1. Vehicle set-up

1. Flash ArduSub to the flight controller and set the frame type to match the thruster layout (4 thrusters: vectored horizontal pair and two vertical, or your layout).
2. Calibrate the compass and accelerometers on land, then check the thruster directions in a tank with the props on.
3. Configure the companion computer to send MAVLink to the topside on UDP 14550 and H.264 video on UDP 5600, which is the ArduSub default.
4. Do a pool test before every season: depth hold, heading hold, and leaks (watch the enclosure for 30 minutes at 2 m).

## 2. Topside

```bash
pip install -e "software[bot,joystick]"
shirebot drive --connection udpin:0.0.0.0:14550
```

| Gamepad | Action |
| --- | --- |
| Left stick | forward/back, turn |
| Right stick | up/down, sideways |
| A / B | arm / disarm |
| X / Y | manual / depth hold |
| LB / RB | gain down / up (25, 50, 75, 100%) |

Practise first with the simulator: `shirebot drive --sim`.

Video: `shirebot video` prints a GStreamer pipeline for live view; `shirebot video --record dive.mp4` records it.

## 3. Cage inspection

```bash
shirebot inspect --site "Lakeside" --cage C3 --operator Chikondi --connection udpin:0.0.0.0:14550
```

Type one line per finding. Depth and heading are taken from the vehicle.

```
> h high hole near the north corner, about 10 cm
> d 4
> f low light fouling on the top panel
> q
```

Letters: `h` hole, `t` tear, `f` fouling, `d` dead fish (with a count), `s` sick fish, `p` predator, `m` mooring, `o` other. Severity is `low`, `medium` (the default) or `high`.

The log is saved after every line, so a crash loses nothing. On `q` you get an HTML report to share with the farmer and a JSONL file for records. Make CSV later with `shirebot report C3.jsonl --csv C3.csv`.

Holes, predators and anything marked `high` are listed under **Act today**.

## Safety

* Two people at every dive: a pilot and a tether handler.
* Life jackets on boats and cage walkways. No dives in storms or strong wind.
* Keep the tether clear of propellers, moorings and nets.
* Disarm before handling the vehicle. The thrusters can cut fingers.
