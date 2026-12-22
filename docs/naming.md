# ShireEye naming

Every ShireEye product is named **Shire + what it does**. The name comes from the Shire River, which flows from Lake Malawi to Chikwawa and Nsanje.

* **Customers** hear the business message.
* **Partners, engineers and evaluators** get the technical description and the model code.

## Product family

| Name | Business message | Technical description | Model code |
| --- | --- | --- | --- |
| ShireEye | Early warning for fish farms | The whole system: ShireNode, ShireBot, ShireOS, ShireAlert, ShireView and ShireCare | SE |
| ShireNode | A solar station that texts you when your water turns bad | ESP32 logger in a 3D-printed case, with ShireSense probes, ShirePower and ShireLink | SE-N1 |
| ShireSense | Probes that read your water | Dissolved-oxygen, pH, temperature and water-level probes | SE-S1-O2, SE-S1-PH, SE-S1-T, SE-S1-L |
| ShirePower | Runs on sunlight | Solar panel, charge controller and battery pack | SE-P1 |
| ShireLink | Works on ordinary phone networks | LTE Cat-1 modem with 2G fallback, for SMS and data | SE-L1 |
| ShireBot | Checks your cages without a diver | Tethered inspection ROV built from open ROV parts | SE-B1 |
| ShireCam | Clear pictures in low light | Low-light camera and lights on ShireBot | SE-C1 |
| ShireTether | 50 m reach from shore or boat | 50 m tether and topside link to a laptop or phone | SE-T1 |
| ShireOS | One open software for every Shire device | Open firmware for ShireNode and control software for ShireBot | ShireOS 0.1.1 |
| ShireAlert | Plain alerts in Chichewa and English | SMS alert service with limits each farmer agrees | Service |
| ShireView | Your farm's data on any phone or PC | Web dashboard and data export for farmers, researchers and extension officers | Service |
| ShireCare | Trained technicians who install, check and repair | Installation, calibration, spot-check and repair service | Service |
| ShireEye Challenge | Build the next Shire tool | Hackathon with six months of coaching for 5 teams | Programme |

## Model codes

`SE-<letter><generation>`, for example `SE-N1` (first-generation ShireNode).

* Letters: N node, S sense, P power, L link, B bot, C cam, T tether.
* Station serials add four digits: `SE-N1-0007`. The serial is the ShireOS device id and is printed on the station label.
* ShireOS uses semantic versions (`MAJOR.MINOR.PATCH`). The firmware reports its version in every upload.

## In code

| Product | Where in this repository |
| --- | --- |
| ShireNode firmware | `firmware/shirenode` |
| ShireSense drivers | `firmware/shirenode/src/hal_sensors.*` |
| ShireLink modem | `firmware/shirenode/src/hal_modem.*` |
| ShireAlert | `software/src/shirealert`, and the generated table in `firmware/.../generated_tables.h` |
| ShireView | `software/src/shireview` |
| ShireBot topside | `software/src/shirebot` |

## Before selling

A web search on 21 Dec 2026 found no other product called ShireEye. The other names have not been searched. Do a trademark search with Malawi's Registrar General before using the names commercially.
