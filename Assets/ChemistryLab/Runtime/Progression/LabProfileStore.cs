using System;
using System.Collections.Generic;
using System.IO;
using UnityEngine;

namespace ChemistryLab.Desktop
{
    [Serializable]
    public sealed class LabProfile
    {
        public int SchemaVersion = 1;
        public int Credits = LabSafetySystem.StartingCredits;
        public long Experience;
        public float Health = 100f;
        public bool RespiratorOwned, RespiratorEquipped, GasTrapConnected;
        public bool FanOn = true;
        public int IncidentCount;
        public float TotalExposure;
        public double BrokerageRemainder;
        public int Upgrades, SpareVessels, BrokenStations, CampaignIndex;
        public long ContractSerial;
        public long ReceiptSerial;
        public int OrganicLabTokens;
        public long OrganicLabLastFreeUtcTicks;
        public string PinnedContract;
        public bool InventoryMigrated, SuppliesInitialized;
        public List<LabStockEntry> Stock = new List<LabStockEntry>();
        public List<SynthesizedBatch> Batches = new List<SynthesizedBatch>();
        public List<SynthesizedBatch> Discoveries = new List<SynthesizedBatch>();
        public List<LabContractOffer> Offers = new List<LabContractOffer>();
        public List<string> Observed = new List<string>();
        public List<LabReactionRecord> ObservedReactions = new List<LabReactionRecord>();
        public List<string> Grants = new List<string>();
        public List<LabIncidentRecord> Incidents = new List<LabIncidentRecord>();
        public List<LabTradeReceipt> Receipts = new List<LabTradeReceipt>();
    }

    public enum LabTradeKind { Supply, Brokerage, SpareVessel, Respirator, Upgrade }

    [Serializable]
    public sealed class LabTradeReceipt
    {
        public long Serial;
        public string Utc, Formula, BatchId;
        public LabTradeKind Kind;
        public LabUpgrade Upgrade;
        public double Grams;
        public float PurityFraction;
        public int CreditChange, Balance;

        public string Number => Serial.ToString("D6", System.Globalization.CultureInfo.InvariantCulture);

        public string ItemName
        {
            get
            {
                switch (Kind)
                {
                    case LabTradeKind.SpareVessel:
                        return LabLocalization.Text("Bình dự phòng", "Spare vessel");
                    case LabTradeKind.Respirator:
                        return LabLocalization.Text("Mặt nạ lọc độc", "Respirator");
                    case LabTradeKind.Upgrade:
                        foreach (var offer in LabEconomySystem.Upgrades)
                            if (offer.Upgrade == Upgrade) return offer.Name;
                        return LabLocalization.Text("Nâng cấp thiết bị", "Equipment upgrade");
                    default:
                        return Formula;
                }
            }
        }
    }

    [Serializable]
    public sealed class LabReactionRecord
    {
        public string Id, Product, Equation, FirstUtc;
        public bool Derived, Redox;
    }

    [Serializable]
    public sealed class LabStockEntry
    {
        public string ChemicalId;
        public double Grams;
    }

    [Serializable]
    public sealed class LabIncidentRecord
    {
        public string Utc, Formula;
        public LabStation Station;
        public CatastropheTrigger Catastrophe;
        public float HealthLost;
        public int CreditsLost;
        public bool Evacuated, Protected;
    }

    /// <summary>One atomic document for inventory, credits, discoveries and fulfilment.</summary>
    public sealed class LabProfileStore
    {
        private readonly string path;
        public LabProfile Data { get; }
        public bool SavePending { get; private set; }

        public LabProfileStore(string path = null)
        {
            this.path = path;
            Data = Read(path) ?? Read(path == null ? null : path + ".bak") ?? new LabProfile();
            Data.Credits = Math.Max(0, Data.Credits);
            Data.OrganicLabTokens = Math.Max(0, Data.OrganicLabTokens);
            Data.Experience = Math.Max(0L, Data.Experience);
            Data.Health = Mathf.Clamp(Data.Health, 0f, 100f);
            if (!(Data.BrokerageRemainder >= 0d && Data.BrokerageRemainder < 1d)) Data.BrokerageRemainder = 0d;
            Data.Stock ??= new List<LabStockEntry>();
            Data.Batches ??= new List<SynthesizedBatch>();
            Data.Discoveries ??= new List<SynthesizedBatch>();
            Data.Offers ??= new List<LabContractOffer>();
            Data.Observed ??= new List<string>();
            Data.ObservedReactions ??= new List<LabReactionRecord>();
            Data.Grants ??= new List<string>();
            Data.Incidents ??= new List<LabIncidentRecord>();
            Data.Receipts ??= new List<LabTradeReceipt>();
            Data.Receipts.RemoveAll(receipt => receipt == null);
        }

        public bool Save()
        {
            if (path == null) return true;
            var temporary = path + ".tmp";
            try
            {
                Directory.CreateDirectory(Path.GetDirectoryName(Path.GetFullPath(path)));
                using (var file = new FileStream(temporary, FileMode.Create, FileAccess.Write, FileShare.None))
                {
                    using (var writer = new StreamWriter(file, new System.Text.UTF8Encoding(false), 4096, true))
                        writer.Write(JsonUtility.ToJson(Data, true));
                    file.Flush(true);
                }
                if (File.Exists(path)) File.Replace(temporary, path, path + ".bak");
                else File.Move(temporary, path);
                SavePending = false;
                return true;
            }
            catch (Exception error) when (error is IOException || error is UnauthorizedAccessException)
            {
                if (!SavePending) Debug.LogWarning("Could not save lab-progression.json: " + error.Message);
                SavePending = true;
                return false;
            }
        }

        private static LabProfile Read(string path)
        {
            if (path == null || !File.Exists(path)) return null;
            try
            {
                var profile = JsonUtility.FromJson<LabProfile>(File.ReadAllText(path));
                return profile != null && profile.SchemaVersion == 1 ? profile : null;
            }
            catch (Exception error) when (error is IOException || error is UnauthorizedAccessException || error is ArgumentException)
            {
                Debug.LogWarning("Could not read lab progression: " + error.Message);
                return null;
            }
        }
    }
}
