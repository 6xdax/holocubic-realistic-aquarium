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
