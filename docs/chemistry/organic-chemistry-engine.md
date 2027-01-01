# Hóa học hữu cơ trong game / Organic chemistry engine

Mẫu hữu cơ và thuốc thử vô cơ dùng chung một bộ xét phản ứng. Mỗi bình chỉ
ghi nhận một phản ứng trước khi rửa. Nếu thiếu điều kiện, game giữ lại mẫu
và giải thích lý do. Không tìm thấy quy tắc không có nghĩa là các chất trơ.

[Machine-readable contract / Dữ liệu đối chiếu](organic-chemistry-engine.json)

## Thứ tự xét / Resolution order

After [tray staging and loading](../gameplay/staged-sample-reaction-presentation.md),
`ReactionSimulator.Evaluate` aggregates grams by chemical ID and creates a
`ReactionEvaluationContext` with the vessel environment.
[ReactionRulePipeline](../../Assets/ChemistryLab/Runtime/Chemistry/IReactionRuleProvider.cs)
asks each `IReactionRuleProvider` in ascending priority until one returns a
`ReactionRuleMatch`.

| Priority | Provider | Responsibility |
| --- | --- | --- |
| 0 | Curated | Preserve reviewed equations, properties and safety consequences. |
| 100 | Redox | Resolve reviewed electron-transfer rules. |
| 200 | DynamicInorganic | Derive supported inorganic pairs. |
| 300 | ExtendedSynthesis | Match additional bounded synthesis routes. |
| 400 | OrganicFunctionalGroup | Consider a positive-mass organic sample and eligible partners. |

[ReactionConditionEngine](reaction-condition-engine.md) assesses the winner.
A blocked match keeps its equation and reason. No lower-priority rule gets a
second chance. An unsupported mixture can return `NoMatch`. Successful
organic rules estimate product mass but disable batch collection.

## Dữ liệu và quy tắc / Data and rules

[OrganicLabChemistry](../../Assets/ChemistryLab/Runtime/Chemistry/OrganicLabChemistry.cs)
loads [organic-lab.json](../../Assets/ChemistryLab/Resources/Chemistry/organic-lab.json).
Each entry in `groups[].samples[]` has a local ID. Runtime IDs start with
`organic-lab-`. Keep molecular formula, condensed structure and group tags
distinct. Isomers can share a formula. Localize names, sources and aromas,
keeping symbols unchanged.

[OrganicReactionEngine.TryResolve](../../Assets/ChemistryLab/Runtime/Chemistry/OrganicReactionEngine.cs)
checks catalogue carbonate and enzyme mappings first. It then visits samples
in catalogue order and positive-mass partner IDs in ordinal order, resolving
partners through `RuntimeChemicalRegistry`. The companion's `selector` and
`partner` are descriptive filters. A vertical bar means alternatives and
a plus means both are required. C# owns eligibility and condition checks.

| Family | Input or group | In-game result / Hiện tượng |
| --- | --- | --- |
| `carbonate` | CarboxylicAcid with organic-lab-bicarbonate or organic-lab-carbonate | CO₂ bubbles / Bọt khí CO₂ |
| `hydrolysis` | hydrolysis[].sugar with organic-lab-water + mapped enzyme | Mapped sugar products / Các đường theo bảng ánh xạ |
| `neutralization` | CarboxylicAcid with sodium-hydroxide or potassium-hydroxide | Salt and water / Muối và nước |
| `soap` | FattyAcid + CarboxylicAcid with sodium-hydroxide or potassium-hydroxide | Fatty acid salt / Muối axit béo |
| `esterification` | CarboxylicAcid with Alcohol + sulfuric-acid | Reversible Fischer model, immiscible upper ester layer / Este hóa Fischer thuận nghịch, lớp este nổi phía trên |
| `saponification` | Ester with sodium-hydroxide or potassium-hydroxide | Carboxylate and alcohol / Muối cacboxylat và ancol |
| `chelation` | Polyol with Cu(OH)₂ | Deep blue copper–polyol complex / Phức đồng–polyol xanh lam đậm |
| `fehling` | Aldehyde or ReducingSugar with Cu(OH)₂ | Brick-red Cu₂O precipitate / Kết tủa Cu₂O đỏ gạch |
| `tollens` | Aldehyde or ReducingSugar with silver-nitrate + ammonia | Ag mirror on glass / Lớp bạc Ag phủ thành bình |
| `baeyer` | Alkene or Enediol with potassium-permanganate | Purple KMnO₄ fades, brown MnO₂ appears / Màu tím KMnO₄ nhạt dần, xuất hiện MnO₂ nâu |
| `iodine` | Enediol with I₂ | Brown iodine fades / Màu nâu của iốt nhạt dần |
| `phenolate` | Phenol with iron-chloride | Violet ferric phenolate with FeCl₃ / Phức phenolat sắt(III) màu tím với FeCl₃ |
| `amphoteric` | AminoAcid with hydrochloric-acid or sodium-hydroxide | Proton gain or loss / Nhận hoặc nhường proton |

## Kiểm chứng / Regression cases

- In `OrganicReactionEngine.ValidateOrThrow()`, glucose with the Cu(OH)₂
  intermediate selects `chelation` at game temperature 69 °C and `fehling`
  at 70 °C. The latter illustrates Benedict/Fehling-type reduction through
  one simplified family.
- With glucose, copper sulfate and sodium hydroxide, curated
  `copper-hydroxide` wins. `CopperFollowUp` uses the estimated precipitate
  mass for an `OrganicFollowUp` preview. It creates no second commitment or batch.
- Check sucrose with the wrong enzyme for `Blocked`. Check the reversible
  ester arrow and upper layer, then the Tollens film on glass.
  `ReactionVisualResolver` derives the visual profile from the outcome and
  additions. Keep the equation and one-line caption readable over the vessel.

## Giới hạn / Scientific limits

Mô hình chỉ minh họa một số biến đổi. Không dùng để hướng dẫn thực hành
hay đánh giá an toàn. The engine approximates a single reactive site.
Colours, aromas, layer separation, temperature gates and yields are teaching
cues. They do not predict equilibrium, selectivity, general miscibility,
complete mixture composition or safe operating conditions.
