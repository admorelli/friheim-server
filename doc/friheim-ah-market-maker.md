# Friheim Auction House market maker

Status: **implemented on branch `growth/ah-market-maker`, off by default,
not merged, not deployed.** Enabling it is a deliberate per-realm operator
decision after reviewing reference prices.

## Why

A fresh realm has an empty Auction House: nobody lists because nobody
buys, nobody buys because nothing is listed. The market maker kickstarts
liquidity for a short whitelist of progression staples (potions, wings,
gemstones, refine materials) at prices that are deliberately bad:

- **Sell listings are overpriced**: `reference + sell_markup_percent`
  (default +35%).
- **Buy orders are underpriced**: `reference − buy_discount_percent`
  (default −35%), before the normal 5% AH tax on the seller.

Any player offering a fair price beats it on both sides. It is a floor
and a ceiling of last resort, not a competitor.

## Rules (server-enforced)

1. **Off by default, per realm.** `friheim_ah_mm_config.enabled = 0` and
   every seeded whitelist row `enabled = 0`. Each realm has its own
   database, so Pure/Swift/Storm are configured independently. Setting
   `enabled = 0` withdraws all live market-maker rows on the next tick
   (every 10 minutes) and blocks trades immediately.
2. **Whitelist only, plain stackables only.** Items come from
   `friheim_ah_mm_item`; equipment, cards, refine, grades and random
   options are never posted (same item-type set as player buy orders).
3. **Reference prices are operator-set, never market-derived.** Player
   listings cannot move them, so there is no price to pump and no wash
   trade that profits: buying from the market maker and selling back
   into it always loses the spread plus tax. A spread floor
   (`min_spread_percent`, default 20%) is enforced even if the config
   asks for less, and the sell price never undercuts an NPC shop price.
4. **Zeny only.** No episode tokens, barter, earned credits or cosmetic
   credits. Multi-currency markets stay player-only.
5. **Transparent.** Every row has `is_market_maker = 1`, account 0, and
   seller/buyer name `[Friheim MM]`, shown in the in-game window, the
   `@ah` dialogue, the site and the launcher like any player name.
   History rows name `[Friheim MM]` as counterpart.
6. **It only posts; it never trades.** It does not buy player listings,
   sell into player buy orders, or trade with itself. Players choose.
7. **Players first, no undercutting.** It does not post a sell listing
   while a player ask for the item exists inside the no-undercut band
   (cheapest ask ≤ 300% of the market-maker price by default), nor a
   buy order while a player bid exists inside the symmetric band. It
   also stands down per item once player quantity at or below its sell
   price reaches `liquidity_player_qty` (default 100). Only absurd
   asks/bids far outside the band are ignored, so one troll listing
   cannot block kickstart liquidity forever.
8. **Kickstart auto-off.** Once active player listings reach
   `kickstart_player_listings` (default 300) **and** distinct player
   sellers reach `kickstart_distinct_sellers` (default 50), it sets
   `enabled = 0`, withdraws its rows, logs `auto_off` in the ledger,
   and stays off until an operator deliberately re-enables it.
9. **Caps.** Per realm config: live listings/orders
   (`max_active_listings`/`max_active_orders`), units per posting
   (`stock_per_item`/`buy_qty_per_item`, optional per-item `max_stock`),
   posted+traded units per item per UTC day
   (`max_qty_per_item_per_day`), posted+traded zeny value per UTC day
   (`max_zeny_per_day`), units per account per UTC day
   (`per_account_daily_qty`), and a per-account per-item cooldown
   between market-maker trades (`cooldown_minutes`). Trade caps are
   checked in all four in-game trade paths (dialogue/window ×
   buy/sell-into-order) and fail closed if config is unreadable.
   Note: cap checks are read-then-trade, so two characters of one
   account trading in the same second can overshoot a cap by at most
   the stock of one posting; the atomic escrow decrement still bounds
   total stock.
10. **Sink, not faucet, accounting.** Sell stock is minted by posting;
    zeny paid by a buyer is **burned** (no claim). Buy-order escrow is
    minted within the daily caps; items sold into it are **burned**.
    Expiry/withdrawal burns stock and escrow the same way. The normal
    AH tax still applies when a player sells into a market-maker buy
    order. Every post/trade/expiry/withdraw/auto-off is a
    `friheim_ah_mm_ledger` row (plus `logmes`), so minted vs burned
    zeny per UTC day is one query:

    ```sql
    SELECT day, kind, SUM(amount), SUM(zeny_value)
    FROM friheim_ah_mm_ledger GROUP BY day, kind ORDER BY day DESC;
    ```

    `post_buy`/`trade_buy` zeny is minted escrow paid out to players;
    `trade_sell` zeny is burned. With the default spread and equal
    volumes the pair is net-negative (a sink) before tax.

## Configuration

Tables (created/seeded by the script on init and in
`sql-files/friheim_auction_house.sql`; `INSERT IGNORE`, so operator
edits survive restarts):

- `friheim_ah_mm_config(key, value, note)` — see the seed notes.
- `friheim_ah_mm_item(item_id, reference_price, enabled, sell_enabled,
  buy_enabled, max_stock, note)` — seeded progression staples with
  reference = NPC buy price, all disabled. **Review every reference
  price for the realm before enabling**; NPC price is a starting anchor,
  not a market price (e.g. Elunium/Oridecon usually trade above it).
- `friheim_ah_mm_ledger(...)` — audit log, `day` is UTC epoch day.

Enable example (one realm database, after price review):

```sql
UPDATE friheim_ah_mm_item SET enabled = 1 WHERE item_id IN (504, 601, 985);
UPDATE friheim_ah_mm_config SET value = 1 WHERE `key` = 'enabled';
-- takes effect on the next 10-minute tick; disable any time with value = 0
```

### Suggested per-realm caps (starting point, tune from the ledger)

| key | Pure | Swift | Storm |
| --- | ---: | ---: | ---: |
| `sell_markup_percent` / `buy_discount_percent` | 35 / 35 | 30 / 30 | 25 / 25 |
| `stock_per_item` / `buy_qty_per_item` | 20 | 50 | 100 |
| `max_active_listings` / `max_active_orders` | 24 | 24 | 24 |
| `max_qty_per_item_per_day` | 100 | 250 | 500 |
| `max_zeny_per_day` | 2,000,000 | 5,000,000 | 10,000,000 |
| `per_account_daily_qty` | 40 | 100 | 200 |
| `cooldown_minutes` | 60 | 30 | 15 |
| `liquidity_player_qty` | 100 | 200 | 500 |
| `kickstart_player_listings` / `kickstart_distinct_sellers` | 300 / 50 | 300 / 50 | 300 / 50 |

Faster realms burn consumables faster, so stock and caps scale up while
the spread narrows; the auto-off thresholds stay about market breadth,
not pace.

## Known limits / before enabling in production

- **Panel API (site/launcher) trades are not covered yet.** The API
  writes the same tables from another repo; it must honour
  `is_market_maker` (burn proceeds/items instead of claiming to
  account 0, enforce the same caps/cooldown, show the `[Friheim MM]`
  marking) before the market maker is enabled on a realm where API
  buying is live. Until then a market-maker row bought through the API
  would create a claim for account 0 and bypass caps. This is why the
  feature ships disabled.
- Reference prices are static until an operator edits them; stale
  prices are safe (spread + caps) but may make one side useless.
- Blue/green: both generations may tick; withdrawals/expiry use sweep
  tokens and postings are deduplicated by live-row checks, but two
  generations could each post one listing for the same item in the
  same tick window. Caps still bound the total.

## Files

- `npc/custom/friheim/ah_market_maker.txt` — config/whitelist/ledger
  schema, 10-minute tick, posting, stand-down, auto-off.
- `npc/custom/friheim/auction_house.txt` — `is_market_maker` column,
  trade guard/record subroutines, burn-on-trade, burn-on-expiry.
- `sql-files/friheim_auction_house.sql` — same schema/seeds for
  explicit application.
- `tools/friheim_ah_market_maker_test.py` — static invariants +
  pricing/cap simulation (no live server needed).
- `doc/friheim-ah-market-maker-news-draft.md` — unpublished news draft.
