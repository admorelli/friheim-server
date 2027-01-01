# News draft — do not publish yet

Draft for the Friheim site/launcher news, to publish only if and when
the Auction House market maker is actually enabled on a realm. Prices
and thresholds below are the defaults from
`doc/friheim-ah-market-maker.md`; update them to the realm's real
config before publishing.

---

## A market maker for an empty Auction House — deliberately bad prices

A brand-new realm has a chicken-and-egg problem: nobody lists because
nobody buys, and nobody buys because nothing is listed. So Friheim is
testing a small, transparent market maker in the Auction House.

You will recognise it: its listings and buy orders are marked
**[Friheim MM]**. It only handles a short list of progression staples —
potions, wings, gemstones, refine materials — and only in zeny.

Its prices are deliberately bad. It **sells about 35% above** the
reference price and **buys about 35% below** it, before the usual
Auction House tax. Any player offering a fair price beats it on both
sides, and it steps aside for an item as soon as players are supplying
it. It never buys your listings or sells into your buy orders; it only
posts its own offers and lets you decide.

There are strict daily caps on how much it can post and trade, a
cooldown between trades, and every offer it makes is logged. Zeny paid
to it is burned, not recycled. And once the player market is alive —
enough listings from enough different sellers — it switches itself off
for good.

Think of it as a floor and a ceiling of last resort while the real
market wakes up. The real market is you.
