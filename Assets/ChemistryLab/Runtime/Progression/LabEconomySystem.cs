using System;
using System.Collections.Generic;

namespace ChemistryLab.Desktop
{
    public enum LabUpgrade { Storage, RecoveryI, RecoveryII, RecoveryIII, HoodShield, SupplyDiscount, RarePackages }

    public enum LabModuleId
    {
        PrecisionHotplate,
        AutoFumeScrubber,
        QuickReagentCarousel,
        SafetyAlarmBeacon,
        EmergencyMedStation,
        AnalyticalMonitor,
        OrganicDistillationRig,
        ExpandedGlasswareWall
    }

    public readonly struct LabUpgradeOffer
    {
        public readonly LabUpgrade Upgrade;
        public readonly int Rank, Price;
        private readonly string vi, en;

        public LabUpgradeOffer(LabUpgrade upgrade, int rank, int price, string vi, string en)
        { Upgrade = upgrade; Rank = rank; Price = price; this.vi = vi; this.en = en; }
        public string Name => LabLocalization.Text(vi, en);
    }

    public readonly struct LabModuleOffer
    {
        public readonly LabModuleId Id;
        public readonly int Rank, Price;
        private readonly string nameVi, nameEn, benefitVi, benefitEn, stationVi, stationEn;

        public LabModuleOffer(
            LabModuleId id,
            int rank,
            int price,
            string stationVi,
            string stationEn,
            string nameVi,
            string nameEn,
            string benefitVi,
            string benefitEn)
        {
            Id = id;
            Rank = rank;
            Price = price;
            this.stationVi = stationVi;
            this.stationEn = stationEn;
            this.nameVi = nameVi;
            this.nameEn = nameEn;
            this.benefitVi = benefitVi;
            this.benefitEn = benefitEn;
        }

        public string Name => LabLocalization.Text(nameVi, nameEn);
        public string Benefit => LabLocalization.Text(benefitVi, benefitEn);
        public string StationLabel => LabLocalization.Text(stationVi, stationEn);
    }

    public sealed class LabEconomySystem
    {
        public const int SparePrice = 120;
        public const int RecoveryCredits = 150;
        public const int RetainedReceipts = 50;
        public static readonly IReadOnlyList<LabUpgradeOffer> Upgrades = Array.AsReadOnly(new[]
        {
            new LabUpgradeOffer(LabUpgrade.Storage, 2, 260, "Kho mở rộng · +16 lô", "Expanded storage · +16 batches"),
            new LabUpgradeOffer(LabUpgrade.RecoveryI, 2, 200, "Thu hồi I · +2%", "Recovery I · +2%"),
            new LabUpgradeOffer(LabUpgrade.RecoveryII, 4, 420, "Thu hồi II · +4%", "Recovery II · +4%"),
            new LabUpgradeOffer(LabUpgrade.RecoveryIII, 6, 660, "Thu hồi III · +6%", "Recovery III · +6%"),
            new LabUpgradeOffer(LabUpgrade.HoodShield, 3, 450, "Kính chắn cường lực tủ hút", "Reinforced hood sash"),
            new LabUpgradeOffer(LabUpgrade.SupplyDiscount, 4, 380, "Chiết khấu nguyên liệu · 15%", "Supply discount · 15%"),
            new LabUpgradeOffer(LabUpgrade.RarePackages, 4, 320, "Gói nguyên liệu hiếm · 250 g", "Rare supply packs · 250 g")
        });

        public static readonly IReadOnlyList<LabModuleOffer> Modules = Array.AsReadOnly(new[]
        {
            new LabModuleOffer(
                LabModuleId.PrecisionHotplate, 1, 180,
                "Bàn trung tâm", "Workbench",
                "Bếp gia nhiệt chính xác", "Precision hotplate",
                "E / R để gia nhiệt tại bàn · quá tải nhiệt tích lũy chậm hơn 20%",
                "E / R to heat at the bench · thermal overload builds up 20% slower"),
            new LabModuleOffer(
                LabModuleId.AutoFumeScrubber, 1, 240,
                "Tủ hút", "Fume hood",
                "Hệ lọc khí tự động", "Auto fume scrubber",
                "Tự bật quạt tủ hút khi nạp mẫu nguy hại, lọc khí nhanh hơn 25%",
                "Auto-starts hood fan on hazardous loads and clears air 25% faster"),
            new LabModuleOffer(
                LabModuleId.QuickReagentCarousel, 1, 160,
                "Bàn trung tâm", "Workbench",
                "Giá xoay thuốc thử nhanh", "Quick reagent carousel",
                "Nhắm một trong sáu lọ rồi nhấn E để lấy mẫu tại bàn",
                "Aim at any of six vials and press E to pick up a sample at the bench"),
            new LabModuleOffer(
                LabModuleId.SafetyAlarmBeacon, 1, 150,
                "Tủ hút & Bàn", "Hood & Bench",
                "Đèn còi cảnh báo thông minh", "Smart alarm beacon",
                "Thêm +1.2 s thời gian cảnh báo trước sự cố & đèn báo 3D trên tường",
                "Adds +1.2 s warning buffer before vessel failure with 3D wall beacons"),
            new LabModuleOffer(
                LabModuleId.EmergencyMedStation, 2, 220,
                "Khu an toàn", "Safety zone",
                "Trạm hồi sức & rửa mắt", "Med & eyewash station",
                "Nhấn E tại trạm để hồi 100 HP (40 tín dụng; miễn phí khi < 50 HP hoặc ≥ 95 HP)",
                "Press E to restore 100 HP (40 credits; free below 50 HP or ≥ 95 HP)"),
            new LabModuleOffer(
                LabModuleId.AnalyticalMonitor, 2, 280,
                "Bàn phân tích", "Analysis desk",
                "Màn hình phổ kế đa kênh", "Multi-channel spectrometer",
                "Tăng 10% EXP từ khám phá, nhiệm vụ và hợp đồng",
                "Grants 10% more EXP from discoveries, missions and contracts"),
            new LabModuleOffer(
                LabModuleId.OrganicDistillationRig, 2, 340,
                "Bàn trung tâm", "Workbench",
                "Bộ chưng cất hữu cơ", "Organic distillation rig",
                "Tặng ngay +1 Lab Token khi xây & +3% hiệu suất thu hồi",
                "Grants +1 Lab Token on build and +3% recovery yield"),
            new LabModuleOffer(
                LabModuleId.ExpandedGlasswareWall, 3, 300,
                "Kho tường", "Storage wall",
                "Tủ dụng cụ mở rộng", "Expanded glassware wall",
                "+8 sức chứa kho lô và +2 bình dự phòng tối đa",
                "+8 batch storage capacity and +2 maximum spare vessels")
        });

        public event Action<LabModuleId> ModuleBuilt;

        private readonly LabProfileStore store;
        private readonly LabSafetySystem safety;
        private readonly SynthesizedInventory inventory;
        private readonly Dictionary<string, LabStockEntry> stock = new Dictionary<string, LabStockEntry>(StringComparer.Ordinal);

        public LabEconomySystem(LabProfileStore store, LabSafetySystem safety, SynthesizedInventory inventory)
        {
            this.store = store;
            this.safety = safety;
            this.inventory = inventory;
            foreach (var entry in store.Data.Stock)
                if (entry != null && !string.IsNullOrEmpty(entry.ChemicalId) && entry.Grams >= 0d && !double.IsInfinity(entry.Grams))
                    stock[entry.ChemicalId] = entry;
            if (store.Data.SuppliesInitialized) return;
            foreach (var chemical in DesktopChemistryDatabase.AllChemicals)
                if (chemical.Id != "water") AddStock(chemical.Id, CostPerGram(chemical) > 1.3d ? 180d : 350d);
            store.Data.SuppliesInitialized = true;
        }

        public int Rank => (int)Math.Floor((1d + Math.Sqrt(1d + .08d * store.Data.Experience)) * .5d);
        public int MaxSpares => HasModule(LabModuleId.ExpandedGlasswareWall) ? 10 : 8;
        public int Capacity => (Owns(LabUpgrade.Storage) ? 44 : 28)
            + (HasModule(LabModuleId.ExpandedGlasswareWall) ? 8 : 0);
        public float RecoveryBonus => (Owns(LabUpgrade.RecoveryIII) ? .06f
            : Owns(LabUpgrade.RecoveryII) ? .04f : Owns(LabUpgrade.RecoveryI) ? .02f : 0f)
            + (HasModule(LabModuleId.OrganicDistillationRig) ? .03f : 0f);
        public int Spares => store.Data.SpareVessels;
        public IReadOnlyList<LabTradeReceipt> Receipts => store.Data.Receipts;
        public bool Owns(LabUpgrade upgrade) => (store.Data.Upgrades & (1 << (int)upgrade)) != 0;
        public bool HasModule(LabModuleId id) => (store.Data.BuiltModules & (1 << (int)id)) != 0;

        public int BuiltModuleCount
        {
            get
            {
                var count = 0;
                for (var i = 0; i < Modules.Count; i++)
                    if (HasModule(Modules[i].Id)) count++;
                return count;
            }
        }

        public double StockFor(string id) => id == "water" ? double.PositiveInfinity
            : id != null && stock.TryGetValue(id, out var entry) ? entry.Grams : 0d;

        public bool TryWithdraw(string id, double grams)
        {
            if (!(grams > 0d) || double.IsInfinity(grams)) return false;
            if (id == "water") return true;
            if (string.IsNullOrEmpty(id) || !stock.TryGetValue(id, out var entry)
                || entry.Grams <= 0d || entry.Grams + .000001d < grams) return false;
            entry.Grams = Math.Max(0d, entry.Grams - grams);
            return true;
        }

        private void AddStock(string id, double grams)
        {
            if (id == "water") return;
            if (!stock.TryGetValue(id, out var entry))
            {
                entry = new LabStockEntry { ChemicalId = id };
                stock.Add(id, entry);
                store.Data.Stock.Add(entry);
            }
            entry.Grams += grams;
        }

        public int BuyPrice(string id, int grams)
        {
            if (grams != 25 && grams != 100 && grams != 250) return -1;
            var chemical = RuntimeChemicalRegistry.GetChemical(id);
            if (chemical == null) return -1;
            if (chemical.Id == "water") return 0;
            var curated = DesktopChemistryDatabase.GetChemical(id) != null;
            if (!curated && !store.Data.Discoveries.Exists(item => item.ChemicalId == id)) return -1;
            var unit = CostPerGram(chemical) * (curated ? 1d : 1.45d);
            if (grams == 250 && unit > 1.3d && !Owns(LabUpgrade.RarePackages)) return -1;
            return (int)Math.Ceiling(unit * grams * (grams == 25 ? 1d : grams == 100 ? .91d : .84d)
                * (Owns(LabUpgrade.SupplyDiscount) ? .85d : 1d));
        }

        public bool Buy(string id, int grams)
        {
            var price = BuyPrice(id, grams);
            if (!safety.TrySpend(price)) return false;
            AddStock(id, grams);
            FileReceipt(new LabTradeReceipt
            {
                Kind = LabTradeKind.Supply, Formula = RuntimeChemicalRegistry.GetChemical(id).Formula,
                Grams = grams, CreditChange = -price
            });
            return true;
        }

        public int SellPrice(SynthesizedBatch batch, double grams, float premium = 0f)
        {
            var value = Appraise(batch, grams, premium);
            return value <= 0d ? 0 : (int)Math.Min(int.MaxValue, Math.Floor(value + (premium == 0f ? store.Data.BrokerageRemainder : 0d)));
        }

        private static double Appraise(SynthesizedBatch batch, double grams, float premium)
        {
            if (batch == null || !(grams > 0d) || double.IsInfinity(grams) || grams > batch.AvailableGrams + .000001d)
                return 0;
            var definition = RuntimeChemicalRegistry.GetChemical(batch.ChemicalId);
            var baseValue = definition == null ? 2.2d : Math.Max(2.2d, CostPerGram(definition) * 2.8d);
            var quality = .4d + .6d * Math.Max(0f, Math.Min(1f, batch.PurityFraction));
            var rarity = (batch.Confidence == CompoundConfidence.RuleDerived ? 1.12d : 1d)
                * (1d + Math.Min(4, Math.Max(0, batch.SynthesisDepth - 1)) * .14d);
            return baseValue * grams * quality * rarity * (1d + premium);
        }

        public bool TrySell(string batchId, double grams, out int credits)
        {
            credits = 0;
            var batch = inventory.Find(batchId);
            var value = Appraise(batch, grams, 0f);
            if (value <= 0d || !inventory.TryConsume(batchId, grams, out _, exact: true, persist: false)) return false;
            var accrued = value + store.Data.BrokerageRemainder;
            credits = (int)Math.Min(int.MaxValue, Math.Floor(accrued));
            store.Data.BrokerageRemainder = accrued - Math.Floor(accrued);
            var previousBalance = safety.Credits;
            safety.Credit(credits);
            FileReceipt(new LabTradeReceipt
            {
                Kind = LabTradeKind.Brokerage, Formula = batch.Formula, BatchId = batch.BatchId,
                Grams = grams, PurityFraction = batch.PurityFraction, CreditChange = safety.Credits - previousBalance
            });
            return true;
        }

        public bool BuyUpgrade(LabUpgrade upgrade)
        {
            foreach (var offer in Upgrades)
            {
                if (offer.Upgrade != upgrade) continue;
                if (Rank < offer.Rank || Owns(upgrade) || !safety.TrySpend(offer.Price)) return false;
                store.Data.Upgrades |= 1 << (int)upgrade;
                FileReceipt(new LabTradeReceipt { Kind = LabTradeKind.Upgrade, Upgrade = upgrade, CreditChange = -offer.Price });
                return true;
            }
            return false;
        }

        public bool BuildModule(LabModuleId id)
        {
            foreach (var offer in Modules)
            {
                if (offer.Id != id) continue;
                if (Rank < offer.Rank || HasModule(id) || !safety.TrySpend(offer.Price)) return false;
                store.Data.BuiltModules |= 1 << (int)id;
                if (id == LabModuleId.OrganicDistillationRig && store.Data.OrganicLabTokens < int.MaxValue)
                    store.Data.OrganicLabTokens++;
                FileReceipt(new LabTradeReceipt
                {
                    Kind = LabTradeKind.BuildModule,
                    BuiltModule = id,
                    CreditChange = -offer.Price
                });
                ModuleBuilt?.Invoke(id);
                return true;
            }
            return false;
        }

        public bool BuySpare()
        {
            if (Spares >= MaxSpares || !safety.TrySpend(SparePrice)) return false;
            store.Data.SpareVessels++;
            FileReceipt(new LabTradeReceipt { Kind = LabTradeKind.SpareVessel, CreditChange = -SparePrice });
            return true;
        }

        public bool BuyRespirator()
        {
            if (!safety.BuyRespirator()) return false;
            FileReceipt(new LabTradeReceipt { Kind = LabTradeKind.Respirator, CreditChange = -LabSafetySystem.RespiratorPrice });
            return true;
        }

        private void FileReceipt(LabTradeReceipt receipt)
        {
            receipt.Serial = ++store.Data.ReceiptSerial;
            receipt.Utc = DateTime.UtcNow.ToString("O", System.Globalization.CultureInfo.InvariantCulture);
            receipt.Balance = safety.Credits;
            var receipts = store.Data.Receipts;
            receipts.Add(receipt);
            if (receipts.Count > RetainedReceipts) receipts.RemoveRange(0, receipts.Count - RetainedReceipts);
            store.Save();
        }

        public bool TryRecovery(ResearchObjective objective, out int credits)
        {
            credits = 0;
            if (objective == null || string.IsNullOrEmpty(objective.Id)) return false;
            var qualifiesForGrant = safety.Credits < 100;
            var isOffer = objective.Id.StartsWith("offer-", StringComparison.Ordinal);
            // Key contract grants per campaign chapter (not disposable offer serials) to block refresh exploits.
            var chapter = isOffer ? LabProgressionSystem.ChapterAt(store.Data.CampaignIndex) : 0;
            var stockGrantKey = isOffer ? "recovery-stock:offer-chapter:" + chapter : null;
            var cashGrantKey = isOffer ? "recovery-cash:offer-chapter:" + chapter : objective.Id;
            var canGrantOfferStock = stockGrantKey == null || !store.Data.Grants.Contains(stockGrantKey);

            var granted = false;
            if (qualifiesForGrant && canGrantOfferStock)
            {
                foreach (var need in objective.Inputs)
                {
                    var shortage = need.Grams - StockFor(need.ChemicalId);
                    if (!(shortage > .001d)) continue;
                    AddStock(need.ChemicalId, shortage);
                    granted = true;
                }
                if (granted && stockGrantKey != null) store.Data.Grants.Add(stockGrantKey);
            }
            if (objective.RequiresPpe && !safety.RespiratorOwned && safety.Credits < LabSafetySystem.RespiratorPrice)
            {
                store.Data.Grants.Add("ppe-loan");
                store.Data.RespiratorOwned = true;
                store.Data.RespiratorEquipped = true;
                granted = true;
            }
            if (!granted) return false;
            if (qualifiesForGrant && !store.Data.Grants.Contains(cashGrantKey))
            {
                store.Data.Grants.Add(cashGrantKey);
                safety.Credit(RecoveryCredits);
                credits = RecoveryCredits;
            }
            store.Save();
            return true;
        }

        private static double CostPerGram(ChemicalDefinition chemical)
        {
            if (chemical.Id == "water") return .10d;
            if (chemical.Id.StartsWith("silver-", StringComparison.Ordinal)
                || chemical.Id == "potassium-permanganate" || chemical.Id == "lead-nitrate") return 2.12d;
            if (chemical.Id.EndsWith("-acid", StringComparison.Ordinal)
                || chemical.Id.StartsWith("sodium-", StringComparison.Ordinal)) return .52d;
            if (CompoundGenerationMatrix.TryFindNormalised(chemical.Formula, out var info)
                && (info.Hazards & (ChemicalHazardFlags.Oxidizer | ChemicalHazardFlags.HeavyMetal)) != 0) return 1.55d;
            if (chemical.Id.StartsWith("synth-", StringComparison.Ordinal)) return 1.04d;
            return .88d;
        }
    }
}
