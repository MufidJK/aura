// Copy this file to secrets.h (in this same folder) and fill in your own values.
// secrets.h is listed in .gitignore and must NEVER be committed: this repository is
// public. This example file holds fake values only.
//
// Where the real values come from: your HiveMQ Cloud cluster (free plan). Open the
// cluster, "Overview" for the host name and the port, and "Access Management" to make a
// device credential (a user name and a password). See firmware/README.md,
// "WiFi and MQTT".
//
// Without secrets.h the firmware still builds and runs, with MQTT switched off: it says
// so at boot, in "status", and on the screen ("net: off (no secrets)").
//
// The WiFi name and password are NOT here: they are typed on the phone in the setup
// hotspot and kept by the WiFi stack (firmware/README.md).

#pragma once

// The host name of the cluster, from the HiveMQ Cloud overview page (no "mqtts://").
#define MQTT_HOST "0123456789abcdef0123456789abcdef.s1.eu.hivemq.cloud"
// The TLS port of HiveMQ Cloud.
#define MQTT_PORT 8883
// The device credential made in HiveMQ Cloud, "Access Management".
#define MQTT_USER "change-me"
#define MQTT_PASSWORD "change-me"
