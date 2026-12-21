# Calibration

Calibrate before installation, then monthly, and after cleaning or replacing a probe. Send the commands from an admin phone, or type them on the USB serial console for 10 seconds after power-on. Each command uses the station's latest reading, so wait for one reading (or power-cycle) after placing the probe.

Record every calibration in the ShireCare log: date, station, probe, buffer or method, and the mV value the station replies with.

## Dissolved oxygen (galvanic probe, DFRobot SEN0237 or similar)

1. Fill the probe cap with fresh electrolyte if needed and let a new membrane settle for at least 30 minutes.
2. **Saturation point.** Hold the probe in **air-saturated water**: water that has been stirred or bubbled with an aquarium pump for 10 minutes, at the pond's temperature. Keep the temperature probe in the same water.
3. Send `CAL DO`. The station stores the probe output and the water temperature.
4. Optional **zero point.** Put the probe in a zero-oxygen solution (sodium sulphite) and send `CAL DO0`. Rinse well afterwards.

ShireOS then computes oxygen as

```latex
\mathrm{DO} = \frac{V - V_0}{V_{sat}(T) - V_0}\, C^{*}(T, P)
```

* `C*(T, P)` is the saturation concentration from the Benson and Krause equation (APHA Standard Methods 4500-O), corrected for air pressure at the station's altitude.
* `V_sat(T)` shifts the saturation voltage by 35 mV per degree C from the calibration temperature. That is the DFRobot board's figure: check it by calibrating at two temperatures.

**Check:** air-saturated water at 25 C should read about 8.3 mg/L at sea level and about 7.8 mg/L at Lake Malawi's altitude (474 m).

## pH (two buffers)

1. Rinse the probe in clean water and blot it dry.
2. Put it in **pH 7.00** buffer, wait 2 minutes, and send `CAL PH7`.
3. Rinse, put it in **pH 4.00** buffer, wait 2 minutes, and send `CAL PH4`.
4. Check in pH 7 again: it should read 7.0 within 0.1.

Readings are compensated for temperature with the Nernst slope. Replace a probe whose pH 7 and pH 4 outputs differ by less than about 120 mV (a worn probe).

## Water level (ultrasonic, downward-looking)

Measure the water depth under the sensor with a ruler, say 110 cm, and send `CAL LEVEL 110`. The station stores the sensor's height above the floor and switches the level probe on. Then set site limits, for example `SET LEVEL_LOW 60` and `SET LEVEL_HIGH 160`.

## Temperature (DS18B20)

No calibration is needed. Check it against a reference thermometer: it should agree within 0.5 C.

## Field validation (milestone MS4)

Compare the station with the reference meter monthly at every site. The station passes when oxygen is within plus or minus 0.5 mg/L, pH within 0.2 and temperature within 0.5 C.
