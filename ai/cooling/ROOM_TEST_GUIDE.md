# Room test: a page for the helpers

We test if AURA can say how warm a bedroom will be 30 minutes from now, while the AC runs.

**Stop and unplug the device when anything on it is hot or smells.**

## What is saved

- **Saved:** room temperature and humidity about every 15 seconds, if the sensor works,
  when the AC went on or off and what did it, and if device and recorder were online.
- **Not saved:** if somebody is in the room, the radar, the light, WiFi names, email, or
  password. No camera, no microphone. The AC times still show something about when the room
  is used.
- **Who can see it:** the files stay in one folder on the recording laptop, not in the public
  project. The report has numbers only: no name, address, date, or time. As always, everybody
  with a dashboard login can see the room live on the dashboard.
- **Delete it any time:** just ask. The folder and the report are deleted.

## In the room

Use the AC as you always do. If the device may not notice it (for example the AC's own
remote), send the time when it goes on **and** when it goes off. When in doubt, send it.

## At the laptop

Plug in the laptop, turn off sleep, keep the lid open and the internet on. In PowerShell:

```powershell
cd C:\aura\dashboard
npm run record:room -- --out C:\aura-room-data          # log in as on the dashboard
# In a second window, to add a time (on or off):
npm run record:ac -- --out C:\aura-room-data on 21:05   # yesterday: add --day 2026-12-26
```

- Keep the folder outside OneDrive and other cloud folders.
- Check the line it prints every 3 minutes: the temperature makes sense, the readings go up,
  and "AC" matches the room. On **WARNING**, check the device and the internet.
- "AC unknown" or wrong: add the time the AC **really** went on or off. If it has been off
  for long, add `off` with the time now. Never add "now" for an AC that went on earlier.
- A wrong time: delete its line in the file of that day.
- Stop with **Ctrl+C**. Starting again adds to the same files.

## A good session

The AC is **off for at least 30 minutes**, then **on for at least 1 hour**, with the recorder
running the whole time (start it 35 minutes before). We need **at least 10 sessions**. The
first 3 are only for learning the room.
