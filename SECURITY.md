# Security

## ⚠️ This repo is PUBLIC

Anyone on the internet can see everything that is committed, **including old commit history**. Deleting a file in a later commit does **not** remove it from the history.

### Never commit:

- WiFi passwords (the SSID is OK, the password is not)
- MQTT broker usernames/passwords
- Telegram bot tokens, API keys (LLM, Supabase, etc.)
- Private keys, certificates, `.env` files
- Personal data of members or testers (home address, phone number)

### The right way

Keep secrets in a local file that is already listed in `.gitignore`. Then commit only the **example** file, with fake values:

| Real file (do NOT commit) | Example file (OK to commit) |
|---|---|
| `firmware/.../secrets.h` | `firmware/.../secrets.example.h` |
| `dashboard/.env` | `dashboard/.env.example` |

Example content of `secrets.example.h`:

```cpp
#define WIFI_SSID     "your-wifi-name"
#define WIFI_PASSWORD "change-me"
#define MQTT_USER     "change-me"
#define MQTT_PASSWORD "change-me"
```

Each member copies the example file to make the real file, then fills in their own values on their own laptop.

### Before you commit, make this a habit:

```bash
git status   # check which files are going to be committed
git diff --staged   # check what is inside them
```

## If you commit a secret by mistake

1. **Change the secret right away** (change the WiFi password, revoke the token, create a new API key). This is the most important step, because you should assume that a pushed secret has already leaked.
2. Tell Mufid (the repo owner).
3. Only after that, clean up the history if needed.

GitHub also has **secret scanning + push protection**, which can stop a push if it detects a token. It is a safety net. It does not replace the habit of checking before you commit.

## Report a security vulnerability

Did you find a security vulnerability in the AURA device or software? Do not open a public issue. Report it through the **Security > Report a vulnerability** tab in this repo, or contact Mufid directly.

## Electrical safety

Raden (QC) must check every part that touches 220V mains before anyone tries it. The first version of this device is designed to run on 5V and to control the AC through IR, with no direct connection to 220V.
