#!/usr/bin/env python3
"""Validation for the Friheim AH market maker (branch growth/ah-market-maker).

Static invariants over the NPC scripts / SQL / docs plus a small
simulation of the pricing and cap rules. No live server or database
needed; run from the repo root:

    python3 tools/friheim_ah_market_maker_test.py

Exit code 0 = all checks passed.
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
MM = (ROOT / "npc/custom/friheim/ah_market_maker.txt").read_text()
AH = (ROOT / "npc/custom/friheim/auction_house.txt").read_text()
SQL = (ROOT / "sql-files/friheim_auction_house.sql").read_text()
CUSTOM = (ROOT / "npc/scripts_custom.conf").read_text()
DOC = (ROOT / "doc/friheim-ah-market-maker.md").read_text()

failures = []


def check(name, cond):
    print(("PASS " if cond else "FAIL ") + name)
    if not cond:
        failures.append(name)


# --- wiring / defaults -------------------------------------------------
check("MM script loaded after AH script",
      CUSTOM.index("auction_house.txt") < CUSTOM.index("ah_market_maker.txt"))
check("enabled defaults to 0 in script seed", "('enabled',0," in MM)
check("enabled defaults to 0 in SQL seed", "('enabled',0," in SQL)
seed_items = re.findall(r"\((\d+),(\d+),0,'", MM)
check("whitelist seeded disabled (>=10 items)", len(seed_items) >= 10)
check("no whitelist row seeded enabled",
      not re.search(r"friheim_ah_mm_item[^;]*,\s*1\s*,'", MM))
check("MM rows marked [Friheim MM]", MM.count("'[Friheim MM]'") == 2)
check("MM rows account 0 + is_market_maker=1",
      MM.count("VALUES (0,0,'[Friheim MM]'") == 2 and "is_market_maker" in MM)
check("zeny only (no other currency in MM postings)",
      MM.count("'zeny',1,") == 1 and MM.count("'zeny',") >= 2
      and "earned_credit" not in MM and "cosmetic_credit" not in MM)

# --- rules present in code ---------------------------------------------
for token, name in [
    ("sell_markup_percent", "sell markup config"),
    ("buy_discount_percent", "buy discount config"),
    ("min_spread_percent", "spread floor config"),
    ("max_qty_per_item_per_day", "per-item daily qty cap"),
    ("max_zeny_per_day", "daily zeny cap"),
    ("per_account_daily_qty", "per-account daily cap"),
    ("cooldown_minutes", "cooldown config"),
    ("liquidity_player_qty", "per-item liquidity stand-down"),
    ("no_undercut_band_percent", "no-undercut band"),
    ("kickstart_player_listings", "kickstart listings threshold"),
    ("kickstart_distinct_sellers", "kickstart sellers threshold"),
    ("'auto_off'", "auto-off ledger kind"),
    ("ITEMINFO_BUY", "never undercut NPC shop price"),
]:
    check(name, token in MM)
check("reference price never derived from player listings",
      "reference_price" in MM and "AVG(`price`)" not in MM)
check("plain stackables only (buy-order item types)",
      ".@type != 0 && .@type != 2 && .@type != 3" in MM)
check("withdraw on disable", "if (!.mm_enabled)" in MM and "S_MmWithdraw" in MM)
check("ledger + logmes on post", MM.count("logmes \"[Friheim MM] post_") == 2)

# --- AH trade hooks ------------------------------------------------------
check("trade guard defined", "S_MmTradeCheck:" in AH)
check("trade guard fails closed when disabled",
      "if (.@n != 1 || .@enabled[0] != 1)" in AH)
check("guard called in all 4 trade paths", AH.count("callsub S_MmTradeCheck;") == 4)
check("record called in all 4 trade paths", AH.count("callsub S_MmTradeRecord;") == 4)
check("expiry burns MM rows, claims only player rows",
      AH.count("`is_market_maker`=1") >= 2 and AH.count("`is_market_maker`=0") >= 2)
check("is_market_maker column ensured by AH OnInit",
      AH.count("ADD COLUMN IF NOT EXISTS `is_market_maker`") == 2)
check("doc states API caveat + off by default",
      "Panel API" in DOC and "off by default" in DOC)

# --- pricing simulation (mirrors S_MmTick formulas) ---------------------
def prices(ref, markup=35, discount=35, min_spread=20, npc_buy=0):
    markup = min(max(markup, min_spread), 500)
    discount = min(max(discount, min_spread), 90)
    sell = (ref * (100 + markup) + 99) // 100
    buy = max(1, ref * (100 - discount) // 100)
    if npc_buy > 0 and sell <= npc_buy:
        sell = npc_buy + 1
    return sell, buy


for ref in (10, 180, 250, 1200, 5000, 1100):
    sell, buy = prices(ref, npc_buy=ref)
    check(f"ref {ref}: buy < ref < sell ({buy} < {ref} < {sell})",
          buy < ref < sell)
    # Wash round-trip: buy from MM, sell back into MM, minus 5% tax.
    proceeds = buy - buy * 5 // 100
    check(f"ref {ref}: wash round-trip loses ({proceeds} < {sell})",
          proceeds < sell)
sell, buy = prices(1000, markup=1, discount=1)  # config below floor
check("spread floor enforced", sell >= 1200 and buy <= 800)
sell, buy = prices(100, markup=35, npc_buy=200)
check("sell never undercuts NPC shop", sell == 201)

# --- cap simulation ------------------------------------------------------
def post_qty(stock, qty_left, zeny_left, price):
    qty = min(stock, qty_left)
    if qty > zeny_left // price:
        qty = zeny_left // price
    return qty


check("stock cap binds", post_qty(20, 100, 10**9, 100) == 20)
check("daily qty cap binds", post_qty(20, 3, 10**9, 100) == 3)
check("daily zeny cap binds", post_qty(20, 100, 550, 100) == 5)
check("exhausted zeny posts nothing", post_qty(20, 100, 50, 100) == 0)

# No-undercut band: blocked while cheapest ask <= 300% of MM sell price.
def sell_blocked(min_ask, mm_sell, band=300):
    return min_ask > 0 and min_ask * 100 <= mm_sell * band


check("player ask at MM price blocks", sell_blocked(1350, 1350))
check("player ask 2x MM price blocks (no undercut)", sell_blocked(2700, 1350))
check("absurd ask 10x does not block kickstart", not sell_blocked(13500, 1350))
check("empty market does not block", not sell_blocked(0, 1350))

# Kickstart auto-off needs both thresholds.
def auto_off(listings, sellers, lt=300, st=50):
    return listings >= lt and sellers >= st


check("auto-off at both thresholds", auto_off(300, 50))
check("no auto-off on listings alone", not auto_off(10000, 3))
check("no auto-off on sellers alone", not auto_off(10, 500))

print()
if failures:
    print(f"{len(failures)} FAILURE(S): {failures}")
    sys.exit(1)
print("All market-maker checks passed.")
