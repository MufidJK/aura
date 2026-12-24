// Copy this file to secrets.h (in this same folder) and fill in your own values.
// secrets.h is listed in .gitignore and must NEVER be committed: this repository is
// public. This example file holds fake values only.
//
// Where the real values come from: your EMQX Cloud Serverless deployment (free plan).
// Open the deployment, "Overview" for the host name and the port, and "Access Control"
// then "Authentication" to make a device credential (a user name and a password). See
// firmware/README.md, "WiFi and MQTT". Changing the broker only ever needs this file,
// never a code change.
//
// Without secrets.h the firmware still builds and runs, with MQTT switched off: it says
// so at boot, in "status", and on the screen ("net: off (no secrets)").
//
// The WiFi name and password are NOT here: they are typed on the phone in the setup
// hotspot and kept by the WiFi stack (firmware/README.md).

#pragma once

// The host name of the deployment, from the EMQX Cloud Overview page (no "mqtts://").
// This one is fake.
#define MQTT_HOST "abcdef01.ala.eu-central-1.emqxsl.com"
// The TLS port of EMQX Cloud Serverless (MQTT over TLS). It has no plain port.
#define MQTT_PORT 8883
// The device credential made in EMQX Cloud, "Authentication".
#define MQTT_USER "change-me"
#define MQTT_PASSWORD "change-me"

// ---- Optional: a LAN test broker (Mosquitto on a laptop) ---------------------------
// Both macros below are optional. Leave them out for EMQX: the default is TLS with the
// root certificates of lib/aura_net/broker_root_ca.h, and the certificate is always
// checked.
//
// MQTT_TLS: 1 (the default) uses mqtts:// and checks the broker's certificate. 0 uses
// plain mqtt://, which sends the password unencrypted. The firmware accepts 0 ONLY when
// MQTT_HOST is a LAN host: an address in 10.0.0.0/8, 172.16.0.0/12, or 192.168.0.0/16,
// or a name that ends in ".local". For any other host (every hosted broker) MQTT stays
// off and the reason is printed at boot, by the "mqtt" command, and on the net line.
// A plain connection is announced in the log and on the screen ("no TLS").
//
// Example for Mosquitto on a laptop (see firmware/README.md, "Local test broker"):
//   #define MQTT_HOST "192.168.x.y"
//   #define MQTT_PORT 1883
//   #define MQTT_TLS 0
//
// MQTT_CA_PEM: a root certificate (PEM text) to trust instead of the embedded roots,
// for a local broker with TLS and its own CA. Only allowed with MQTT_TLS 1. The host
// must be a NAME that matches the broker's certificate (for example "laptop.local"):
// with an IP address the name check fails.
//
// #define MQTT_TLS 0
// #define MQTT_CA_PEM "-----BEGIN CERTIFICATE-----\n...\n-----END CERTIFICATE-----\n"
