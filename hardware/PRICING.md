# Neo-81 prototype pricing

**Parts re-checked live on 2026-11-28** (every JLCPCB part number and the LCSC cables). PCB quotes and coupons are from 2026-11-27; the fee page was updated 2026-10-22. Prices are in USD, before shipping and import duty. Prices and stock change daily, so re-check before ordering.

The order assumed is the prototype minimum, **5 bare boards, 2 assembled**, Economic PCBA, parts on one side, except the carrier: **4 assembled of 5** (2026-11-29: one reference, three for the three panels; the fifth bare). JLCPCB's assembly-quantity choices weren't checked: if the quote page doesn't offer 4, assemble all 5 (≈ +$0.75).

## Summary: actual spend

What has been paid so far, from the invoices (kept beside each board's order files: the carrier's in `display-carrier/fab-outputs/rev-A/` and `display-carrier-rev-b/fab-outputs/rev-B/`, the main board's and the panels' in `h7b0-board/fab-outputs/rev-1/`; git-ignored because they carry a home address).

| Date | Purchase | Detail | Paid |
|---|---|---|---|
| 2025-10-16 | 3 × ER-TFT028A2-4 panels (buydisplay / EastRising, order #100094472) | 3 × $7.08 = $21.24 + $10.70 shipping | **$31.94** |
| 2026-11-30 | Display carrier rev A (JLCPCB, order SMT026112964157-Y13) | **5 assembled** (not the 4 priced below) × $10.55 = $52.77 merchandise, − $30.00 discount, + $13.05 Global Standard Line shipping (CPT: any import duty is billed on delivery, not included) | **$35.82** |
| 2026-12-01 | Main board rev 1 (JLCPCB, order SMT026120261046-Y14) | 2 bare × $11.38 + 3 assembled × $63.36 = $212.84, − $35.00 discount = $177.84; $36.20 UPS shipping; $62.25 import taxes; $4.44 duty fee (DDP) | **$280.73** |
| 2026-12-02 | FFC cables (Digi-Key sales order 103283466) | GCT 3 × 50 mm 05-50-A-0050-A-4-06-4-T + 3 × 101 mm -0101-, tin, type A; $8.97 + $4.99 USPS Ground Advantage + ≈ $2.36 tariff (estimate) | **≈ $16.32** |
| 2026-12-21 | Display carrier rev B (JLCPCB, order SMT026122162294-Y15) | 5 assembled × $10.49 = $52.44 merchandise, − $9.00 discount (the bigger coupon used on rev A had expired), + $12.55 Global Standard Direct shipping (CPT: any import duty is billed on delivery, not included) | **$55.99** |
| | **Total so far** | | **≈ $420.80** (+ any duty billed on the carriers' deliveries) |

Still to buy: the LiPo cell (not chosen yet; size depends on the battery compartment). Not counted: the TI-81 donor case and keypad, and the STM32F429 Discovery used for the prototype firmware.

The tables below are the **pre-order estimates**, kept for reference: the carrier was priced at 4 assembled on Economic PCBA (≈ $19.95); the main board at Economic PCBA.

## Display carrier (exact BOM)

| Item | Detail | Cost for 4 assembled |
|---|---|---|
| PCB | 2-layer, 70.47 × 55.72 mm, 1.0 mm, qty 5, 2-day build | $4.00 |
| J1 | XUNPU FPC-05F-50PH20, C2856813, Extended. 9,655 in stock, $0.2737 (2026-11-28) | $1.09 |
| J2 | XUNPU FPC-05F-50PH20, C2856813: **same part as J1** since 2026-11-28, $0.2737 | $1.09 |
| C1–C3, R1 | Basic 0603 parts (C19702, C14663, C25804). Not priced individually: a few cents, plus JLCPCB's minimum part quantities | ≈ $0.20 |
| Setup fee | Economic PCBA | $8.18 |
| Stencil | | $1.53 |
| Extended feeder loading | **1** Extended part (J1 and J2 share it) × $3.07 | $3.07 |
| SMT joints | 122 per board × 4 × $0.0016 | $0.78 |
| Cut links JP1–JP22, probe pad TP1 | Copper only (2026-11-29) | $0 |
| **Total** | | **≈ $19.94** (2 assembled: ≈ $18.47; 5 assembled: ≈ $20.70) |

### Display carrier rev B: J1 candidates (JLCPCB parts API, read live 2026-12-20)

Rev B's J1 needs **top or dual contacts** (the tail goes in without a U-turn), 50 pins at 0.5 mm, ≤ 2.1 mm high. **Decision 2026-12-20: J2 is the FPC-05FB too**, placed so every signal keeps rev A's contact position (the frozen main board's J4 sees positions, not pad numbers; `display-carrier-rev-b/README.md` "J2"). So rev B, like rev A, pays **1 Extended feeder fee**. "Stock" is JLCPCB's assembly stock. Price is JLCPCB's 1–49 price.

| Part | LCSC | Type | Stock | Price | Notes |
|---|---|---|---|---|---|
| **XUNPU FPC-05FB-50PH20** (in the design) | C2856838 | flip lid (back-flip), dual | **22,866** | $0.338 | 2.00 ± 0.10 high; wants FPC 0.30 ± 0.02 with contacts ≥ 3.00. Footprint and 3D model in `libs/` |
| Bossie BX-FPC05-2H50PSX | C18077661 | flip lid (back-flip), dual | 1,957 | $0.239 | **Same drawing as the FPC-05FB** (body 18.5/5.40/4.90, land 3.25/1.80/0.95, 2.10 section): a drop-in second source on the same footprint |
| JXTCONN A05FC-FB50P-H20 | C42447815 | flip lid, dual | 6,411 | $0.288 | Name suggests an FB copy; no datasheet on JLCPCB, **unverified** |
| Hong Cheng HC-FPC-0.5-50P-FHH20 | C19273943 | flip lid, dual, spot gold | 2,776 | $0.313 | 2.00 ± 0.15 high (2.15 max); wants contacts ≥ 3.5 and stiffener ≥ 4.5 (the panel's stiffener is 3.5); new footprint |
| GUOCONN 0.5K-AS-50PWB-RW | C51901234 | slide lock, top | 4,643 | $0.180 | 5.3 deep, 2.0 high; slider at the mouth; new footprint |
| Hong Cheng HC-FPC-0.5-50P-CSH20 | C19273957 | slide lock, top | 3,251 | $0.168 | 2.00 ± 0.15; 5.8 deep at 50 pins; wants stiffener ≥ 4.0; new footprint |
| XUNPU FPC-0.5AS-50PWCR-H20 | C19268214 | slide lock, top | 1,974 | $0.294 | 2.00 ± 0.15; wants stiffener ≥ 4.0; new footprint |

No flip-lid top-contact-only 50-pin part is in stock: the top-only parts are all slide locks. The FPC-05FB costs ≈ $0.10 more per board than the cheapest option, which is negligible next to the $3.07 feeder fee. Rev B's two FB parts cost ≈ $0.68 a board (rev A: 2 × $0.27).

## Main board (full component BOM; prices read live 2026-11-28, ICs and connectors re-read 2026-12-01)

Every part, with values, datasheet references and stock, is in [`h7b0-board/BOM_DRAFT.md`](h7b0-board/BOM_DRAFT.md). This replaces the earlier "~60 passives" estimate. **84 fitted parts per board** (15 ICs, connectors, inductors and crystals + 69 Basic passives and an LED; CSX pull-up R29 added 2026-11-30, BOM_DRAFT correction 14; WRX damping R28 added 2026-11-29, correction 13; Pi self-hold R27 added 2026-11-29, correction 12; Pi boost added 2026-11-28, correction 11; passives consolidated 2026-11-27, BOM_DRAFT correction 9), nothing DNP, and no BOM lines for the keypad pads, the Pi pads or the Tag-Connect footprint. *Updated 2026-11-27 for the BQ25895 charger and the Pi Zero 2 W switch (BOM_DRAFT correction 8).*

| Part | LCSC | Type | Stock (2026-11-28) | Unit price (1–9) |
|---|---|---|---|---|
| STM32H743VGT6 | C730183 | Extended | **874** (2026-12-01; was 268, only 65 orderable, on 11-28) | $11.6619 (2026-12-01) |
| W25Q128JVSIQ | C97521 | **Basic** | 61,498 | $2.1604 |
| BQ25895RTWR (charger; its OTG boost is unused) | C80200 | Extended | **2,622** (2026-12-01; was 5,909) | $1.7331 |
| TPS61023DRLR (Pi 5 V boost from SYS) | C919459 | Extended | 10,405 | $0.2336 |
| FPC-05F-50PH20 (FFC connector, same part as the carrier's J1 and J2) | C2856813 | Extended | 9,655 | $0.2737 |
| 8 MHz crystal, YXC X50328MSB2GI (5032) | C115962 | **Basic** | 501,547 | $0.2428 |
| JST S2B-PH-SM4-TB (LiPo) | C295747 | Extended | 11,870 | $0.2039 |
| AW9364DNR (backlight driver) | C401007 | Extended | 6,908 | $0.1920 |
| TYPE-C-31-M-12 | C165948 | Extended | 391,723 | $0.1874 |
| RT8059GJ5 (3.3 V buck) | C20542 | Extended | 39,055 | $0.1704 |
| 32.768 kHz crystal, Epson FC-135R 32.7680KA-A3 (swapped 2026-12-01 from Basic C32346, which JLCPCB flags "Assembly Difficulty: High" and would move to Standard PCBA) | C6554955 | Extended | 10,124 (2026-12-01) | $0.2122 (2026-12-01) |
| TPD4E05U06DQAR (USB ESD) | C138714 | Extended | 22,012 | $0.0844 |
| 1 µH inductor, FNR4030S1R0MT (L1 charger and L3 Pi boost: 2 per board) | C167865 | Extended | 6,957 | $0.0571 each |
| 2.2 µH buck inductor, SMNR4020-2.2UH | C135262 | Extended | 116,878 | $0.0534 |
| 65 passives, LED + 1N4148W (19 part numbers, all Basic; R28's 33 Ω C23140 added 2026-11-29, price not yet read live; the lowest stock is 30 pF C1658 at 507 k) | various | **Basic** | ≥ 507 k each | ≈ $0.6794 total |
| **Per board** | | | | **≈ $18.39** (2026-12-01 re-read of all 37 lines: **$18.28** with the Y2 swap) |

Dropped since the first estimate: BAT54WS (VBAT now comes from +3V3, see BOM_DRAFT correction 1), the BQ25601 and the RT4812 boost. Added: AW9364DNR, the BQ25895, and the AO3401A back as the Pi switch; on 2026-11-28 the Pi switch (AO3401A, 2N7002) and C31 gave way to the TPS61023 boost with L3, C40–C43, R25, R26 (BOM_DRAFT correction 11; new parts read live that day). All three parts that couldn't be read on 2026-11-27 (AO3401A, 2N7002, 120 Ω) were read on 2026-11-28: all Basic, all in stock. Y1 is Basic; Y2 is Extended since 2026-12-01 (see its row).

| Item | Detail | Cost for 2 assembled |
|---|---|---|
| PCB, 6-layer, **ENIG** | 72.3 × 115 mm, qty 5, 7–8 day build. ENIG is needed for the carbon-pill keypad pads (OSP would be $38.40) | $56.00 |
| *PCB, 4-layer alternative* | *Same size, qty 5, 3–4 day build, HASL/OSP (ENIG not quoted)* | *$30.20* |
| Parts | $18.39 per board × 2 (plus JLCPCB minimum quantities on passives: a few cents) | ≈ $36.78 |
| Setup + stencil | | $9.71 |
| Extended feeder loading | **12** Extended parts × $3.07 | $36.84 |
| SMT joints | ≈ 390 per board × 2 × $0.0016 | ≈ $1.25 |
| **Total (6-layer ENIG)** | | **≈ $140** |

**What the main board actually cost** (ordered 2026-12-01, 3 assembled of 5, Standard PCBA, coupons applied):

| Item | Cost |
|---|---|
| PCB, 5 boards | $21.90 |
| Standard PCBA, 3 boards (parts, fees, setup) | $155.94 |
| **Merchandise** | **$177.84** |
| Shipping | $36.20 |
| Customs duties and taxes | $62.25 |
| Duty and tax disbursement fee | $4.44 |
| **Order total** | **$280.73** |

The estimate above (≈ $140 for 2 assembled) is kept as it was worked out; the difference is mostly the third assembled board and Standard rather than Economic PCBA.

**Where the money goes:** the MCU ($23.52 for two), the ENIG 6-layer PCB, and the Extended feeder fees. All 12 Extended parts are ICs, connectors, power inductors or the LSE crystal; the first 11 have no Basic equivalent in stock (checked 2026-11-27), and the only Basic 32.768 kHz crystal (C32346) is flagged hard to assemble.

## Other items

| Item | Source | Cost |
|---|---|---|
| FFC cable, **50-pin** 0.5 mm, 0.3 mm thick, **same-side contacts** (type A), JUSHUO JS05A series, min 5 | LCSC, **read live 2026-11-29** (stock; 5+ / 50+ price): **50 mm** C2857544 (JS05A-50P-050-4-8) 290, $0.1117 / $0.0894; **60 mm** C18212931 (JS05A-50P-060-3-4) 895, $0.1316 / $0.1028; 80 mm C5371237 (-080-4-8) 585, $0.1344 / $0.1056; 100 mm C2857545 (-100-4-8) 2,735, $0.1516 / $0.1227; 120 mm C5371238 (-120-4-8) 160, $0.1568; 150 mm C2857546 (-150-4-8) 450, $0.1753; 200 mm C2857547 (-200-4-8) 510, $0.2211. Also **-3-4-DJ** variants, sold singly: 50 mm C54557558 1,938, $0.3848 (1+); 100 mm C54557590 1,922, $0.4485 (1+). The suffix (-4-8 / -3-4) differs between lengths; check its stiffener/contact dimensions against J4's drawing before ordering. **Buying:** not a JLCPCB-assembled part. Order it from LCSC and combine the shipment with the JLCPCB order (LCSC help "Combine Your LCSC and JLCPCB Orders": same customer ID and currency; JLCPCB order first, then pick it at LCSC checkout). **Re-read 2026-12-01** (lcsc.com/help-center/ordering-quotation/combine-lcsc-jlcpcb-orders; from a summary of the page, not its verbatim text): pay the JLCPCB order first, then combine at LCSC checkout; same customer ID and currency; the JLCPCB order then ships to LCSC's Hong Kong warehouse (fixed once paid) and goes on with the LCSC parcel; one JLCPCB order per LCSC order; can't be split afterwards; shipping is recalculated and LCSC bills any difference. If the LCSC order was placed first, email support@lcsc.com before it ships. Stock 2026-12-01: 50 mm 290, 60 mm 890. **Live 2026-12-02:** 50 mm C2857544 **90 in stock** (min 5, multiple 5), $0.1117 at 5+; 60 mm C18212931 890, $0.1316; no 70 mm exists in the 50-pin JS05A line (lengths 50/60/80/100/120/150/200); 80 mm C5371237 585, $0.1377; 100 mm C2857545 630, $0.1516. Plan: 5 × 50 mm + 5 × 60 mm, plus 5 × 100 mm for bench bring-up with the boards laid flat side by side (≈ $1.98 total). LCSC checkout 2026-12-02 offered **no combine-with-JLCPCB option**; own shipping: Global Direct $8.34 (10–18 days) + $3 handling = **$13.32**, 4PX $13.11, couriers ≈ $39–42. **Digi-Key alternative (live 2026-12-02)**, GCT FFC05 type A ("Top on Both Sides"), 4 mm exposed ends, 6 mm stiffener, tin (-T) or gold (-G), price at qty 1: 50 mm 05-50-A-0050-A-4-06-4-T 310, $1.43 (-G 444, $2.50); 76 mm -0076-…-T 52, $1.54; 101 mm -0101-…-T 461, $1.56 (-G 391, $2.70). No 60 mm. Molex Premo-Flex type A equivalents $2.56–3.50 each (e.g. 0152660537 50.8 mm, 0151660541 101.6 mm). Digi-Key flags "tariff may apply". **Bought 2026-12-02 from Digi-Key:** 3 × 50 mm + 3 × 101 mm GCT tin, ≈ $16.32 total (see the table at the top); the LCSC cart was not ordered. Recommended: 5 × 50 mm + 5 × 60 mm (≈ $1.22), 80 mm too if unsure (≈ $1.89) | $0.56 (5 × 50 mm) – $1.89 |
| X-ray inspection | JLCPCB may charge for the BQ25895's QFN: $1.64/pc for 1–10 pcs | ≤ $3.28 |
| Hand-soldering labour | Only if a through-hole part is added (the Pi pads J5 are wired by hand, not by JLCPCB) | $3.58/order |

## JLCPCB fee schedule used (Economic PCBA, page updated 2026-10-22)

Setup $8.18 · stencil $1.53 · SMT $0.0016/joint · Extended feeder loading $3.07 per part type (Basic parts free) · hand soldering $3.58/order · X-ray 1–10 pcs $1.64/pc · packing free.

## Refreshing this page

Re-check before every order, and after any BOM change.
- **Parts:** search the part number at `jlcpcb.com/parts/componentSearch?searchTxt=<part>`. Record the C-number, Basic or Extended, stock and the qty-1 price. Pre-order-only parts show a minimum quantity.
- **Boards:** use `cart.jlcpcb.com/quote` with the layer count, size, thickness and qty 5. The build-time option changes the price a lot, especially for 6 layers.
- **Assembly fees:** see `jlcpcb.com/help/article/pcb-assembly-price`. An exact assembly quote needs gerbers uploaded, so do that only when you're actually ordering.
- **Cables and other loose parts:** see lcsc.com.
- **Scripted (2026-12-01):** JLCPCB's parts search answers a plain POST to `https://jlcpcb.com/api/overseas-pcb-order/v1/shoppingCart/smtGood/selectSmtComponentList` with `{"keyword": "<C-number>", "currentPage": 1, "pageSize": 5}`; each hit has `componentLibraryType` (`base` = Basic, `expand` = Extended), `stockCount` and `componentPrices`. Unofficial, so it may change.

Update the date at the top and the totals in the summary.

## Coupons (JLCPCB coupon center, checked 2026-11-27)

The account had **no unused coupons**. Coupons from the coupon center are claimed per account and expire 30–90 days after claiming, so **claim them just before ordering**. JLCPCB's terms say only one coupon can be applied to an order. It isn't clear whether the PCB and assembly parts of a PCBA order count as one order or two; check at checkout.

| Coupon | Terms | Applies to | Effect |
|---|---|---|---|
| **High-Layer PCB $30** | 6+ layers, orders over $5, valid 60 days. The terms also mention "for shipping over $5" | Main board PCB, 6-layer $38.40 | **→ ≈ $8.40.** This makes the 6-layer board cheaper than the 4-layer one ($30.20, or $25.20 with the 4-Layer $5 coupon) |
| 6-Layer PCB Special $20 | 6-layer, orders over $5, 60 days | Main board PCB (fallback) | → $18.40 |
| PCBA $20 | Orders over $100, 30 days | Main board assembly (≈ $90 estimated, so borderline) | −$20 if the order reaches $100 |
| PCBA Special Offer $9 / $6 | Orders over $1, but **the offers expire 2 days after 2026-11-27** | The carrier, if it were ordered now | Too soon: the board isn't routed |
| Layout $90 | Orders over $1, 90 days | JLCPCB's paid PCB layout service | Only if you want JLCPCB to route a board. That means sending them the design |
| 4-Layer PCB $5 | 4-layer, orders over $5 | Main board, if it's 4-layer | −$5 |

Not useful here: the EasyEDA-only coupons (these boards are KiCad), the Batch coupons for orders over $1,000, the stencil coupon (the stencil is already part of the PCBA fee), the parts coupons for orders over $60 (no parts pre-order is needed: the BQ25895 is in stock), and the FPC, CNC, 3D-printing and JLCMC coupons.

**Biggest win: the High-Layer PCB $30 coupon on the 6-layer main board** (about $30 off, so the ≈ $151 total drops to ≈ $121). The carrier is too small to benefit much.

### ENIG on the 6-layer main board (checked 2026-11-27)

ENIG is **not free**, and the coupon terms don't mention it. The live quote for the main board (6-layer, 72.3 × 115 mm, qty 5, 7–8 day build) is **OSP $38.40, ENIG (1 µ") $56.00, so ENIG adds $17.60**. HASL isn't offered on 6-layer boards: the choice is only OSP or ENIG. With the High-Layer $30 coupon, the ENIG board would come to about $26.

ENIG is probably worth it on the main board anyway. The keypad's contact pads sit on that board's front, under the reused TI-81 rubber mat (carbon pills), and bare contact pads need a gold finish: OSP is a solderability coating that wears off and lets the copper oxidise. ENIG is also flatter for the 0.5 mm-pitch LQFP, QFN and FFC parts. The carrier has no exposed contacts, so OSP or HASL is fine there.
