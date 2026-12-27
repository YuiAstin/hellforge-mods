# Currency Probe (research)

A mod can spend the player's requisition and common samples so that it stays spent, on HellForge 0.5.0 (SDK 20), with no
change to HellForge. Tested on game build 25480438.

## How

Buy a leftover catalogue item, 1 to 100 at once, through the game's own store request (`/Progression/buy/v2`). The
backend takes its price times the count from the saved profile, and the reply lowers the game's counter.

| Item | Costs | Steps | Held at most |
|---|---|---|---|
| `D54E01C8` | 50 requisition | 50 to 5,000 | 100 |
| `A27489FB` | 10 requisition | 10 to 1,000 | 500 |
| `7D15960B` | 10 common samples | 10 to 500 | no cap: the saved count grows |

## Results

- An answer takes about 0.1 s. The new balance is there after a restart of the game.
- An item already at its cap is still charged, and its count stays.
- A purchase the balance does not cover is refused: the state reads 6 instead of 2, and nothing changes.
- `7D15960B` is a package of 100 requisition. The game opens it once a purchase and the backend does not, so the mod
  takes the 100 back from the game's copy (`Settle`).

## What does not work this way

- Medals, rare samples and super samples: no unpaid item is sold for them alone and repeatedly.
- `RemoveItemAmount` alone: the backend keeps the old balance.
- `hf_fn_RemoveItemAmount` answers NULL once HellForge has moved the catalogue: call the address after a code check.

HellForge pull request #527 (`spend_currency`, `grant_currency`) replaces this once it is merged.

## Use

Add a line to `HellForgeMods\bridge\currency.txt`: `<number> bal`, or `<number> buy <item 0-2> <count>`, with a new
number each time. It spends the real balance: back up `profiles\<name>\profile.json` first.
