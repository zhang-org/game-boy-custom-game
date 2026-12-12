#!/bin/sh
# Puts the room code service online, with its keys. Needs `npx wrangler login` first. The keys are in two files git ignores:
#   turn.secret    TURN_KEY_ID and TURN_KEY_TOKEN, from Cloudflare's dashboard (Realtime, TURN Server)
#   family.secret  FAMILY_KEY (openssl rand -hex 24) and PARK_URL (the service's address). build.sh in ../park puts it on the cards
#   server.secret  PARK_SERVER: where the Park server is, "your-app-name.fly.dev:55446" (optional; decision 0147, docs/park-server-setup.md)
cd "$(dirname "$0")" || exit 1
# turn.secret and family.secret must be there (without FAMILY_KEY every request gets 403); only server.secret may be missing
for f in turn.secret family.secret; do [ -f "$f" ] || { echo "$f is missing here: see the list above" >&2; exit 1; }; done
export WRANGLER_SEND_METRICS=false CI=1 && npx -y wrangler@4 deploy >/dev/null &&
python3 -c '
import json, os
d = dict(l.strip().split("=", 1) for f in ("turn.secret", "family.secret", "server.secret") if f != "server.secret" or os.path.exists(f) for l in open(f) if "=" in l)
print(json.dumps({k: d[k].strip() for k in ("TURN_KEY_ID", "TURN_KEY_TOKEN", "FAMILY_KEY", "PARK_SERVER") if d.get(k, "").strip()}))' | npx -y wrangler@4 secret bulk 2>&1 | grep -iE 'creat|success|error|fail'
