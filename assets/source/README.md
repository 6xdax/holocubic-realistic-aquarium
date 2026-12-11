# 写实素材原图

三张 PNG 均由本项目通过 OpenAI ImageGen 生成。礁景和首批鱼、造景由 TF 素材打包脚本转换。内置贴图构建脚本以 TF 包里的 7 种鱼、5 种造景和新增生物图集为输入，生成固件从 Flash 读取的 21 张贴图。 [TF 素材打包脚本](../../tools/build_asset_pack.py) · [内置贴图构建脚本](../../tools/build_aquarium_sprites.py)

## 礁景

[reef.png](reef.png)

```text
Use case: photorealistic-natural
Asset type: Original square underwater backdrop texture for the HoloCubic Realistic Aquarium, rendered at a 240×240 screen.
Straight-on underwater aquarium photography, freely composed, with NO fish, NO shrimp, NO snails, NO text, NO bubbles. The upper 62% is quiet deeply shaded dark marine blue water, almost black near the top and edges, with very subtle cyan falloff so tiny independent fish sprites will stand out. Along the bottom quarter is a slim bright-enough ivory sand landing with a few small natural stones. Arrange an asymmetrical mound of textured dark tan-gray coral rock at x=65%, top at y=61%, and a smaller low rock at x=25% with its top at y=88%, both rooted on the sand. Modest realistic pale lilac and ochre encrusting reef life just on the rock surfaces, leaving clear ledges to place independent animated soft-corals later. Natural aquarium side-light from upper left, underwater texture, soft focus toward receding background. Deliberate depth, rich enough rock texture to still read at 120 pixels wide, no physical tank frame, no surface reflection line, no overpowering beams, no separate foreground subjects. Fill the square image. Original composition and assets.
```

## 鱼和造景

[sprites.png](sprites.png)

```text
Use case: photorealistic-natural
Asset type: ONE original transparent sprite atlas for a realistic miniature fish tank, assembled as a precise 4-column × 3-row contact sheet on true transparent alpha. 12 isolated subjects, one centered in each equal tile with generous fully transparent gutters. Every fish is a full strict SIDE profile with its mouth/head facing RIGHT and tail on the LEFT, consistent top lighting with fine photographic scales, translucent fins, no shadows outside the subject. Complete fins and tails, fit wholly inside own tile. Plant and coral tufts stand upright with a small visible attachment base, no rock or sand under them.
Exact tile order left to right:
TOP ROW: (1) one neon tetra, slim with cyan-blue lateral stripe and red rear flank; (2) one bright orange common goldfish with reddish-orange tail; (3) one silver and dark striped freshwater angelfish with tall dorsal and ventral fins; (4) one slender white-to-red firefish goby with tall first dorsal fin.
MIDDLE ROW: (1) one royal-blue palette surgeonfish with a yellow tail and near-black palette stripe; (2) one threadfin butterflyfish with a creamy oval body, fine diagonal black markings, dark eye stripe, yellow rear fins and black dorsal spot; (3) one green Halimeda tuft with flattened round segmented blades; (4) one small warm peach Sinularia leather soft coral with several broad upright finger lobes on a single narrow base.
BOTTOM ROW: (1) one feather Caulerpa tuft, three slender vivid green pinnate fronds; (2) one sea lettuce Ulva tuft with short translucent crinkled green blades; (3) one mauve-pink Xenia soft coral tuft with a few slender branches ending in tiny eight-pointed polyps; (4) one black-and-white ocellaris clownfish with bright white bands, complete body and fins.
Real photographic underwater substance, engineered for legibility as tiny graphics on a dark blue reef. Use a perfectly regular full page grid without drawing visible lines, labels, text, dividers, color panel backgrounds, external glows, or water. The final atlas is one transparent PNG. Each cell contains only its one named asset.
```

## 新增生物图集

图集来自 HoloCubic AIO 的 Realistic 鱼缸，包含 6 种鱼、翡翠蟹、清洁虾和马蹄螺。 [原始 PNG](realistic-creatures.png)

```text
Use case: photorealistic-natural
Asset type: one original 3-by-3 sprite atlas for a small photorealistic reef aquarium firmware.
Generate exactly nine isolated, small aquarium animals in a precisely evenly spaced 3 column × 3 row grid on a truly transparent RGBA background. Each animal is centered in its own equal square tile with at least 10% clear margin on every edge. Maximum size and very distinct silhouettes, modest saturation, cool aquarium daylight from the upper left, bright enough to read on dark navy water when downsampled to 14–60 pixels. Crisp side profiles, fine scales and fins, complete uncut silhouettes. No water, floor, plants, shadows, text, grid lines, or collection behind the subjects. All heads point to the RIGHT, all animals are upright with dorsal surfaces on top.
Row 1 left to right: (1) yellowtail blue damselfish Chrysiptera parasema, saturated cobalt-blue compact body and entirely golden-yellow tail only; (2) orange-shoulder tang Acanthurus olivaceus, natural smoky slate and yellow-ochre surgeonfish, a distinct short vivid horizontal orange band immediately behind the gill near the shoulder; (3) deep orange vermilion blood parrot cichlid, very round body, blunt beak-like small mouth and dark visible eye.
Row 2 left to right: (4) green tiger barb, medium deep-bodied olive emerald metallic flanks with bold dark bands and orange-tipped fins; (5) orchid-purple strawberry dottyback Pictichromis porphyrea, narrow sleek violet-magenta fish from nose to tail with a black eye; (6) silver arowana, long slender silvery-scaled side profile with slightly upturned jaw, short paired mouth barbels and extended lower and upper rear fins.
Row 3 left to right: (7) emerald mithrax crab, natural mossy-green compact crab in a slightly elevated three-quarter view with all visible legs and round claws, moving right; (8) skunk cleaner shrimp, translucent red and white side profile with white dorsal stripe and fine forward antennae; use a naturally compact pose that shows the body clearly even when the legs are tiny; (9) trochus top snail, conical textured brown and cream banded shell with small grey forward foot extending to the right. Original aquarium animal photography aesthetic.
```

## 正面鱼贴图

[正面图集](realistic-fish-fronts.png) 使用内置 ImageGen 根据原有的 13 种鱼生成。写实渲染在掉头时使用正面视角，平游使用侧身贴图。

```powershell
python tools/build_aquarium_sprites.py --fronts
```

```text
Use case: photorealistic-natural
Asset type: 4 by 4 transparent sprite atlas of head-on aquarium fish for brief turning frames in a 240×240 realistic aquarium.
Input image 1 is the exact species, ordering and color reference. Each reference fish is shown sideways. In the output change the view of the same fish to a straight-on front view, looking directly into the fish's face. Both eyes or the outer edges of both eyes flank the head. Mouth at the center. Show the rounded or narrow real cross-section of that species, the upright dorsal fin and prominent paired pectoral fins. The tail and back recede behind the head, with strong front-to-back foreshortening. Never show a side-profile fish. Make individual fins crisp; keep natural, subtle aquarium lighting from upper left and localized shadows that make the head look solid, without rim glow.
Use one square canvas and sixteen equal square cells, evenly spaced at x centers 12.5%, 37.5%, 62.5%, 87.5% and the same y centers. Place exactly one fish centered in each of the first thirteen cells, generously isolated on true transparent alpha, none crossing cell edges. Keep the head upright and exactly centered horizontally within each cell. Fill around 60–70% of each cell height; do not standardize the width: angels and butterflyfish are naturally tall and thin, goldfish, parrot and clownfish are rounder. Keep the last three cells completely empty and transparent.
Row 1 from left to right: slender neon tetra with cyan band and a glimpse of crimson; warm golden-orange goldfish; tall pearly silver freshwater angelfish with natural black bands and threadlike ventral fins; vivid cobalt yellowtail damselfish with yellow tail behind.
Row 2 from left to right: olive-gray orange-shoulder tang with orange at the outer gill shoulder; electric cobalt regal blue tang with dark pattern near the gills and yellow tail behind; cream-white red firefish with very fine extended first dorsal ray; deep orange-red round blood parrot cichlid.
Row 3 from left to right: olive green tiger barb with deep green bars and orange-edged fins; rich magenta strawberry dottyback; black and white ocellaris clownfish, black face with curved white bar behind the eyes; elongated silver arowana severely foreshortened from the front, silvery face and small paired lower lip barbels.
Row 4: first cell is a yellow-edged, creamy silver threadfin butterflyfish with dark eye band and pointed snout. Remaining three cells empty.
Aquarium macro photograph texture, photographic detail and colors close to the supplied reference. No side views, three-quarter side silhouettes, cartoon eyes, scenery, shadows beneath the fish, text, grid lines, borders, circles, matte color, water, glow, background, or fake checkerboard.
```
