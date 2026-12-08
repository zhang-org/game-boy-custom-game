#!/bin/sh
# Puts the room code service online, with its keys. Needs `npx wrangler login` first. The keys are in two files git ignores:
#   turn.secret    TURN_KEY_ID and TURN_KEY_TOKEN, from Cloudflare's dashboard (Realtime, TURN Server)
#   family.secret  FAMILY_KEY (openssl rand -hex 24) and PARK_URL (the service's address). build.sh in ../park puts it on the cards
cd "$(dirname "$0")" && export WRANGLER_SEND_METRICS=false CI=1 && npx -y wrangler@4 deploy >/dev/null &&
python3 -c '
import json
d = dict(l.strip().split("=", 1) for f in ("turn.secret", "family.secret") for l in open(f) if "=" in l)
print(json.dumps({k: d[k].strip() for k in ("TURN_KEY_ID", "TURN_KEY_TOKEN", "FAMILY_KEY") if d.get(k, "").strip()}))' | npx -y wrangler@4 secret bulk 2>&1 | grep -iE 'creat|success|error|fail'
