# District profiles
Each district borrows its feel from real cities. We measure a real area, turn it into a few numbers, and generate our own streets from them. No real map geometry goes into the game.

## City mix (agreed by Isaac, 25 Dec 2026)
| District | Cities |
|---|---|
| Foundation | Hong Kong, with the Kowloon Walled City as reference |
| The Undertrack | Tokyo and New York transit |
| Freightline Docks | Rotterdam and Singapore port |
| Halo Row | Tokyo and Bangkok |
| Glasswater Exchange | Singapore and New York |

## Foundation
Measured on 25 Dec 2026 from Overture Maps release 2026-12-16.0, in 300 m circles. Metres, shown as 10% / 50% / 90%.

| | Sham Shui Po | Mong Kok | To Kwa Wan |
|---|---|---|---|
| Buildings measured | 830 | 466 | 347 |
| Building width | 4.5 / 5.3 / 16.3 | 5.4 / 10.9 / 19.0 | 6.0 / 12.3 / 21.5 |
| Building depth | 13.8 / 18.4 / 21.6 | 12.0 / 17.6 / 38.5 | 13.9 / 19.8 / 46.9 |
| Floors | 3.5 / 9 / 14 | 3 / 8 / 21 | 3 / 9 / 28 |
| Row length between lanes | 22 / 55 / 97 | 30 / 49 / 90 | 29 / 60 / 112 |
| Main streets, wall to wall | 11.6 / 18.4 / 31.1 | 10.7 / 16.7 / 31.8 | 10.4 / 16.7 / 32.3 |
| Lanes and gaps under 8 m | 1.8 / 3.1 / 6.6 | 1.8 / 3.3 / 6.5 | 2.1 / 3.8 / 7.2 |
| Buildings touching a neighbour | 96% | 85% | 84% |
| Street block, short side (between street centre lines) | 14 / 58 / 66 | 28 / 59 / 96 | 11 / 56 / 84 |
| Street block, long side | 100 / 117 / 318 | 65 / 107 / 204 | 68 / 126 / 191 |
| Junctions: three-way, four-way | 28, 26 | 32, 27 | 23, 52 |

**Read with care:**
- Floor counts are known for only 196 of the 830 Sham Shui Po buildings; for most of the other two areas.
- "Lanes and gaps" also counts light wells inside a block, so real lanes are probably a little wider.
- Width is the shorter side of each building, which is nearly always the street side here.

**What Foundation uses** (defaults of `FKCStreetProfile`): the Sham Shui Po numbers, changed in four places by design:
- **Street 8 m wide**, not 18 m, so it feels squeezed. Real Hong Kong main streets are surprisingly wide.
- **Heights × 1.5**, so there is almost no sky.
- **Side streets 5 m wide.**
- **Blocks up to 75 m long**, not about 100 m, so there is a turning more often.

![Preview](images/foundation_street_preview.png)

The preview shows the exact blocks the building code places, drawn outside Unreal. The wall colours and shop lights are only for the picture.

## Streets and junctions
`FKCStreetGenerator` divides an area with streets, then fills each block.
- The first cut is a main street, later ones are side streets. A main street runs round the outside.
- Where streets could cross, half do. The rest become T-junctions, so many views end at a building instead of open sky.
- Each block is two rows of buildings back to back with a rear lane between them, like the real 40 m deep blocks. Lanes also cut through the rows.
- Corner buildings have shops and signs on both streets. A shop on the corner is one business on both.
- Plots are whole 2.2 m steps wide and deep, so neighbours' walls really meet. Real widths are rounded to the nearest step, so 4.5 to 5.3 m plots all come out 4.6 m.
- About 1 building in 16 has a rear yard deeper than 15 m, where a block could not be divided evenly.

## Shopfronts and signs
`FKCFacadeGenerator` dresses the street side of each building. It is seeded by the building, so nothing extra is saved.
- Ground-floor rooms on the street become shops: about half open to walk into, a quarter sell over a counter, a quarter shut.
- Each shop has a sign board. More signs hang over the street, from 3.5 m up to 21 m.
- The mix of trades follows 1,692 listed places in central Sham Shui Po, grouped into 11 kinds. Restaurants are by far the most common.
- Sign count, sizes, colours and the open/counter/shut split are set by eye, not measured.
- Words are placeholders ("NOODLES"), not real business names. Text is English because Unreal's default sign font has no Chinese characters.
- An open shop is a second way into the building, beside the street door.

## Trying it in Unreal
Place an `AKCGreyboxStreet` and press Play. It builds a 110 × 100 m area of about 45 buildings, starting at the actor and running along its +X and +Y. Change `Seed` for other streets of the same character, or `Size` for a bigger area. Every building is enterable. It builds all interiors at once (about 45,000 blocks), so expect a pause and keep the area small until BLD-04.

Not built yet: glowing neon, awnings, windows, bends and slanted streets, open squares, rooftop shacks, and lighting.

## Sources and licences
- **Overture Maps** building and street data is under ODbL, because it includes OpenStreetMap. Keep the raw data out of the game and this repo. Credit in the game: "Contains information from OpenStreetMap (openstreetmap.org/copyright) and Overture Maps Foundation, available under the ODbL."
- **Google Earth, Maps and Street View:** look, don't trace. Google's terms are understood to forbid tracing, measuring into a dataset, or building 3D models from them. Not re-checked; read the current terms, or get permission, before any use beyond looking.
- **Hong Kong government 3D models** (portal.csdi.gov.hk) allow commercial use with credit, and would fill in the missing heights. Not used yet.

## Measuring another city
`Tools/CityData/fetch_overture.py` downloads an area, `measure_city.py` measures its buildings and `measure_junctions.py` its blocks and junctions. The three areas above came from the box `114.150 22.305 114.200 22.336`.
