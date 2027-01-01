# Playing with a program instead of a controller

A program on the network can press the buttons and move the sticks of the game, like a controller. It needs no account on
the console, and the real controller goes on working beside it.

This is not a part of the [HTTP API](HTTP_API.md), which only uses the menu. It has its own switch and its own port.

The player has to switch it on first: *Allow external input*, in the settings. Then the menu listens on port 8115, for the
whole local network and for programs on the console, which use `127.0.0.1`. There is no code to type in.

## How it works

Open a TCP connection, keep it open, and send lines. Each line is a JSON object with the **whole controller** as it is
now. What is missing in it is not pressed, or in the middle.

```json
{"buttons": "l2 r2", "leftY": -1, "rightX": 0.25}
{"buttons": "cross", "l2": 0.5}
{}
```

| Field | Value |
|---|---|
| `buttons` | All that are down, with spaces between them: `up`, `down`, `left`, `right`, `cross`, `circle`, `square`, `triangle`, `l1`, `r1`, `l2`, `r2`, `l3`, `r3`, `options`, `touchpad` |
| `leftX`, `leftY`, `rightX`, `rightY` | From -1 to 1; left and up are negative |
| `l2`, `r2` | From 0 to 1, for a trigger that is pulled only a part of the way |

- **Press several at once:** name them in the same line.
- **Hold:** send the same line again, at least once per second. After 2 seconds without a line everything is let go, and
  the connection is closed.
- **Let go:** send a line without the button. Closing the connection lets go of everything.
- A button that is down only for a moment still reaches the game: each change lasts for at least 60 ms, and what comes
  sooner waits.
- A line that is not right gets an answer that says so, and the connection is closed.
- There is one program at a time. A new one takes the place of the one before.

```python
import json, socket, time

with socket.create_connection((console, 8115)) as pad:
    def hold(seconds, **state):
        end = time.time() + seconds
        while time.time() < end:
            pad.sendall(json.dumps(state).encode() + b"\n")
            time.sleep(0.05)

    hold(2, leftY=-1)                      # walk
    hold(1, buttons="l2")                  # aim
    hold(0.5, buttons="l2 r2")             # and shoot
    hold(0.1)                              # nothing
```

## What it can't do

- The menu has to be loaded, and the game has to run. The home screen of the console and the PS button are out of reach.
- It works in the game's pause menu too.
- When another build of the menu is loaded, the connection ends. Connect again after some seconds.

Without a real controller the game stops at "Controller disconnected". It goes on as soon as a program is connected, and
stops again when the program is gone.
