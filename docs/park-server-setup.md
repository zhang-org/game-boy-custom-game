# Setting up the Park server (Fly.io, Chicago)

The Park server is our own small computer in a data centre in Chicago. It runs the games for "Park server" rooms, so nobody's home Wi-Fi sits in the middle ([decision 0147](decisions/0147-server-rooms.md)). It costs money only while it's on, so we turn it on for the holidays and off afterwards, with a button on GitHub.

You do the setup **once**, and the button works for Adam and Charly after that. It takes about 20 minutes. You need:

- a credit or debit card (Fly.io bills by the second; see [what it costs](#what-it-costs)),
- the file `multiplayer/relay/family.secret` (Adam has it; never send it through GitHub),
- to be an admin of the GitHub repo for step 5 (only admins can add secrets),
- Adam's Cloudflare login for step 6 (the room code service runs there).

> **Before you start:** the button and the server's code must be on `main` first (the pull request that adds this guide). The Miyoos only get the "Park server" tab in a later update, so until then the server runs but nobody can join it from a Miyoo.

**Never paste a key, token, the server's name or its address into an issue, a PR, a commit or a chat with someone else.** The repo is public, and so are the button's logs (the button hides these for you).

---

## Step 1: Make a Fly.io account

1. Open **https://fly.io/app/sign-up**.
2. Click **Sign up with GitHub** (easiest) or fill in an email and password.
3. Confirm your email if Fly.io asks.

You land on the **Dashboard**. Fly.io may suggest "launch an app": skip that, the button does it.

## Step 2: Add a card

UDP (what the Miyoos speak) needs a paid feature, and Fly.io doesn't run anything without a card.

1. On the Dashboard, click **Billing** in the menu on the left (or open **https://fly.io/dashboard/personal/billing**).
2. Click **Add credit card** (it may say "Add payment method").
3. Type the card's details and save.

## Step 3: Pick the app's name

The app's name becomes part of the server's address on the internet (`NAME.fly.dev`), so pick one that others can't guess, and keep it to yourself.

1. Make one up: lowercase letters, numbers and dashes, like `christmas-park-` and six random letters, e.g. `christmas-park-qwmzhd`.
2. Write it down somewhere private (a note on your computer). You paste it in steps 5 and 6.

You don't make the app yourself: the button does it the first time it runs. If the button later says the name is taken, pick another one and change the secret `FLY_APP_NAME` (step 5).

## Step 4: Make the Fly.io token for GitHub

The token lets GitHub's button turn the server on and off, and nothing outside your Fly.io account.

1. On the Dashboard, click **Tokens** in the menu on the left (or open **https://fly.io/dashboard/personal/tokens**).
2. Under "Create Org Token" (or "Create token"):
   - **Name:** `github-park-server`
   - **Expiry:** about 3 months, so it lasts past the holidays. (Next year, make a new one the same way.)
3. Click **Create Organization Token** (or "Create").
4. Fly.io shows a long text that starts with `FlyV1 `. **Copy all of it**, including `FlyV1 `. It is shown only once; if you lose it, delete it on this page and make a new one.

Keep this page open or paste it straight into step 5.

## Step 5: Add four secrets to GitHub

1. Open the repo on GitHub: **https://github.com/zhang-org/game-boy-custom-game**.
2. Click **Settings** (the tab with the gear, at the top of the repo; you only see it as an admin).
3. In the menu on the left: **Secrets and variables** -> **Actions**.
4. Click the green **New repository secret**. Add these four, one at a time. Type the **Name** exactly as written (capitals and underscores), paste the **Secret**, click **Add secret**:

| Name | Secret (what to paste) |
|---|---|
| `FLY_API_TOKEN` | the whole token from step 4, starting with `FlyV1 ` |
| `FLY_APP_NAME` | the app's name from step 3, e.g. `christmas-park-qwmzhd` (no `.fly.dev`) |
| `FAMILY_KEY` | from `multiplayer/relay/family.secret`: the text after `FAMILY_KEY=` on that line (not the `FAMILY_KEY=` itself) |
| `PARK_URL` | from the same file: the text after `PARK_URL=` (it starts with `https://`) |

To read `family.secret`: on a Mac, open it with TextEdit (in Finder, right-click it -> Open With -> TextEdit). On Windows, right-click it -> Open with -> Notepad. Don't change it.

Afterwards the page lists the four names (GitHub never shows the values again; to change one, click it and paste a new value).

## Step 6: Tell the room code service where the server is

The room code service (the Cloudflare Worker in `multiplayer/relay/`) hands the Miyoos the server's address. It needs the new code from this PR and one new secret, `PARK_SERVER`. This runs in Adam's Cloudflare account, so Adam (or his Claude agent) does this step, on his own computer, after the PR is merged.

The value is the app's name from step 3, then `.fly.dev:55446`, e.g. `christmas-park-qwmzhd.fly.dev:55446`.

**On a Mac** (Terminal, in the repo folder):

```sh
cd multiplayer/relay
npx wrangler login                      # only if it asks: a browser opens, log in to Cloudflare, click Allow
echo "PARK_SERVER=christmas-park-qwmzhd.fly.dev:55446" > server.secret   # your name, not this one
./deploy.sh
```

`deploy.sh` puts the new Worker online and sets all its secrets, also `PARK_SERVER` from `server.secret` (git ignores that file).

**On Windows** (PowerShell, in the repo folder):

```powershell
cd multiplayer\relay
npx wrangler login                      # only if it asks: a browser opens, log in to Cloudflare, click Allow
npx wrangler deploy
npx wrangler secret put PARK_SERVER
```

The last command asks "Enter a secret value": paste `christmas-park-qwmzhd.fly.dev:55446` (your name) and press Enter. (On Windows `deploy.sh` doesn't run; these do the same for this one secret. The other secrets are already there.)

If the `.fly.dev` name ever doesn't work, use the address instead: on Fly.io's Dashboard, click the app, then **Settings** or **Overview**, and copy the IPv4 address (four numbers with dots, *not* the one marked "shared"). Then `PARK_SERVER` is that address with `:55446`, e.g. `203.0.113.7:55446`.

## Step 7: Turn it on

1. On GitHub, open the repo and click the **Actions** tab (at the top).
2. In the list on the left, click **Park server**.
3. On the right, click **Run workflow** (a grey button with a little arrow).
4. Leave **Branch: main**. Under **What to do**, pick **on**.
5. Click the green **Run workflow**.
6. After a few seconds a new line appears in the list. Click it to watch. The first time takes about 5 to 10 minutes (it builds the server, makes the app and gets its address); later it takes about 3 to 5.
7. A green check means it's on. At the bottom of the run's page, the **Park server** box says:
   - Machines in Chicago: **1 started**
   - Own IPv4 address: **yes**
   - The app's .fly.dev name points to that address: **yes**
   - The server answers there (UDP, the real test): **yes**
   - What the Miyoos see: **ON, rooms open: 0**

   The button itself sends the server a test packet over the internet and waits for its answer, so a green check means UDP really works in Chicago. If the name line says **no**, put the address itself in `PARK_SERVER` (the paragraph just above Step 7). The first time, also try a real Park server room on two Miyoos before anything goes on the gift cards.

A red cross means something went wrong: see [If something goes wrong](#if-something-goes-wrong).

**A new Christmas Park version:** the server and every Miyoo must have the same version. When a new version is merged, run **on** again (it builds the server from `main`) **before** copying the new cards onto the Miyoos. Otherwise the Park server tab says "The Park server has a different Christmas Park version. Ask Adam or Charly." (Nearby, Home Wi-Fi and Direct still work.)

## Is it on?

- Run the button with **status** (steps 1 to 5 above, pick **status**). It changes nothing, and the box at the bottom says what's going on.
- Or on Fly.io: Dashboard -> click the app -> **Machines**: one machine, "started", in `ord` (Chicago). Its **Logs** (in the app's menu, "Monitoring" or "Logs") show lines like `[1234] opened` when someone opens a room. People's addresses are never in the logs.

## Turn it off

Run the button with **off**. The server stops at once, and the Miyoos' Park server tab says the server is off (Nearby, Home Wi-Fi and Direct work as always). The address stays reserved, which costs about $2 a month, so the next **on** is quick.

## After the holidays: make sure it costs nothing

1. Run the button with **off-for-the-year**. It turns the server off and gives the address back.
2. Check: the box at the bottom says **Machines in Chicago: none** and **Own IPv4 address: no**.
3. A few days later, look at Fly.io's **Billing** page: nothing should be added any more after that day.
4. Optional: on Fly.io, delete the token (Dashboard -> Tokens -> the bin next to `github-park-server`), and remove the card (Billing). Next year, add a card and a new token (steps 2, 4 and the `FLY_API_TOKEN` secret in step 5), and run **on**: it gets a new address by itself, and the `.fly.dev` name in step 6 still works.

## What it costs

Fly.io bills by the second. The machine and address prices are the ones decision 0147 checked on 2026-12-12; they can change.

| What | Price | For a week |
|---|---|---|
| The server (smallest machine, shared CPU, 256 MB, Chicago) while it's on | $2.19 a month | about $0.50 |
| Its own IPv4 address (UDP needs one) while you keep it, also when it's off | $2 a month | about $0.50 |
| Data: about 1 GB for 8 people playing an hour | a few cents a GB (not checked) | a few cents |
| Building the server | free (GitHub does it) | $0 |

So about **$1 a week while it's on**, and about **$3 for the holidays**. When it's off: the address only ($2 a month). After **off-for-the-year**: nothing.

## If something goes wrong

Click the red run on the Actions page, then the step with the red cross. The last lines say what happened:

| It says | What to do |
|---|---|
| `... is missing` | A secret from step 5 is missing or misspelled. Check the four names exactly. |
| `Couldn't make the app. Is the name taken?` | Pick another name (step 3), change `FLY_APP_NAME` (step 5) and `PARK_SERVER` (step 6), and run **on** again. |
| `Couldn't get an IPv4 address. Is a card added?` | Step 2. |
| `unauthorized`, `token` or `401` | The token is wrong or has expired: make a new one (step 4) and paste it into `FLY_API_TOKEN`. |
| `It started, but didn't tell the room code service it's on` | `PARK_URL` or `FAMILY_KEY` in GitHub doesn't match `family.secret`, or step 6 hasn't been done yet (the room code service doesn't know the new code). |
| `doesn't answer over UDP at its own IPv4 address` | On Fly.io, open the app's **Logs**: there should be a line `Park server: UDP ...:55446`. If there is, run **off**, then **on** again once. If it still fails, ask Claude: say "the Park server doesn't answer over UDP". |
| `The app's .fly.dev name doesn't point to its own IPv4 address` (a yellow warning) | Put the address itself in `PARK_SERVER` (the paragraph just above Step 7), then run **status**. |
| The run is grey ("skipped") | It was started on another branch. Run it again with **Branch: main**. |
| The deploy failed | Run **on** again once. If it fails again, ask Claude: say "the Park server button failed", and it can read the run's log. |

Running **on** twice does no harm: it never makes a second app or a second address.

## For Claude agents

- The button is `.github/workflows/park-server.yml`; the work is in `multiplayer/server/button.sh` (it also runs locally with flyctl and the four values as environment variables `FLY_API_TOKEN`, `FLY_APP`, `FAMILY_KEY`, `PARK_URL`).
- The server: `multiplayer/server/` (its README explains the packets, the tests and what is still to do). `multiplayer/server/test.sh` tests everything on the computer, with no account and nothing online.
- Never print or commit the app's name, the address, `PARK_URL` or any key. Never run the button or flyctl without Adam or Charly asking.
