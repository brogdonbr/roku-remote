# Simple Roku remote

A big-button Wi-Fi remote for two Rokus, built on a Wemos D1 mini (ESP8266) and powered by USB. A switch picks the room, and each button press goes to that Roku over the home network using Roku's External Control Protocol.

12 buttons: Back, Home, Up, Down, Left, Right, OK, Rewind, Play/Pause, Forward, Vol−, Vol+. Holding an arrow or volume button repeats it.

## Wiring

The buttons form a grid; each one joins a row wire to a column wire.

| | D7 | D0 | D3 | D8 |
|---|---|---|---|---|
| **D1** | Back | Home | Up | OK |
| **D2** | Left | Right | Down | Play/Pause |
| **D5** | Rewind | Forward | Vol− | Vol+ |

Room switch: middle leg to A0, one end to 3V3 (basement), the other to G (family room).

The firmware also reads a fourth row on D6. It's optional: a button joining D6 and D7 opens Plex.

### Front: where the buttons go

![Front of the button board, showing where each button goes](roku-remote-perfboard-front-v2.png)

### Back: the wires

This is the solder side, so left and right are swapped.

![Back of the button board, showing every wire](roku-remote-perfboard-back-v2.png)

## Set up

1. Copy `roku_remote/secrets.h.example` to `roku_remote/secrets.h` and fill in your Wi-Fi (2.4 GHz only) and the two Roku addresses. Git ignores `secrets.h`.
2. On each Roku: Settings > System > Advanced system settings > Control by mobile apps > Network access = Default or Permissive.
3. On a Roku TV, turn on Settings > System > Power > Fast TV start, or it may drop off Wi-Fi when it's off.
4. Reserve both Roku addresses in your router so they don't change.
5. Compile and upload with arduino-cli and the esp8266 core:

```
arduino-cli compile --fqbn esp8266:esp8266:d1_mini roku_remote
arduino-cli upload -p /dev/ttyUSB0 --fqbn esp8266:esp8266:d1_mini roku_remote
arduino-cli monitor -p /dev/ttyUSB0 -c baudrate=115200
```

`DRY_RUN` starts as `true`, so presses are only printed to the serial monitor. Once every button prints the right key, set it to `false` and upload again.

## Status light

- Slow blink: joining Wi-Fi
- Short flash: sent
- Fast flicker: the Roku didn't answer

## Status

Work in progress. The firmware compiles and an earlier build joined Wi-Fi on a D1 mini. The buttons aren't soldered yet, and it hasn't controlled a real TV.
