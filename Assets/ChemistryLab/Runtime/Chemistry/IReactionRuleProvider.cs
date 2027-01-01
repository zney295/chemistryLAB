using System;
using System.Collections.Generic;

namespace ChemistryLab.Desktop
{
    public interface IReactionRuleProvider
    {
        string Name { get; }
        int Priority { get; }
        bool TryResolve(ReactionEvaluationContext context, out ReactionRuleMatch match);
    }

    public sealed class ReactionEvaluationContext
    {
        public readonly IReadOnlyDictionary<string, double> Grams;
        public readonly ReactionEnvironment Environment;
        public readonly bool HasOrganicSamples;

        public ReactionEvaluationContext(IReadOnlyDictionary<string, double> grams, ReactionEnvironment environment)
        {
            Grams = grams;
            Environment = environment;
            foreach (var pair in grams)
                if (pair.Value > 0 && OrganicLabChemistry.IsSampleId(pair.Key)) HasOrganicSamples = true;
        }
    }

    public sealed class ReactionRuleMatch
    {
        public readonly ReactionDefinition Reaction;
        public readonly string Family;
        public readonly bool Generated, IsRedox, Organic;
        public readonly int Electrons;

        public ReactionRuleMatch(ReactionDefinition reaction, string family = null, bool generated = false,
            bool isRedox = false, int electrons = 0, bool organic = false)
        {
            Reaction = reaction ?? throw new ArgumentNullException(nameof(reaction));
            Family = family;
            Generated = generated;
            IsRedox = isRedox;
            Electrons = electrons;
            Organic = organic;
        }
    }

    public sealed class ReactionRulePipeline
    {
        private sealed class Provider : IReactionRuleProvider
        {
            public string Name { get; }
            public int Priority { get; }
            private readonly Func<ReactionEvaluationContext, ReactionRuleMatch> resolve;

            public Provider(string name, int priority, Func<ReactionEvaluationContext, ReactionRuleMatch> resolver)
            {
                Name = name;
                Priority = priority;
                resolve = resolver;
            }

            public bool TryResolve(ReactionEvaluationContext context, out ReactionRuleMatch match)
            {
                match = resolve(context);
                return match != null;
            }
        }

        private readonly List<IReactionRuleProvider> providers = new List<IReactionRuleProvider>();
        public ReactionRulePipeline()
        {
            providers.Add(new Provider("Curated", 0, Curated));
            providers.Add(new Provider("Redox", 100, c =>
                RedoxReactionEngine.TryResolve(c.Grams, c.Environment, out var reaction, out var family, out var count)
                    ? new ReactionRuleMatch(reaction, family, true, true, count) : null));
            providers.Add(new Provider("DynamicInorganic", 200, c =>
                DynamicReactionEngine.TryResolve(c.Grams, out var reaction, out var family)
                    ? new ReactionRuleMatch(reaction, family, true) : null));
            providers.Add(new Provider("ExtendedSynthesis", 300, c =>
                ExtendedSynthesisEngine.TryResolve(c.Grams, out var reaction)
                    ? new ReactionRuleMatch(reaction, "extended-synthesis", true) : null));
            providers.Add(new Provider("OrganicFunctionalGroup", 400, c =>
                c.HasOrganicSamples && OrganicReactionEngine.TryResolve(c, out var reaction)
                    ? new ReactionRuleMatch(reaction, reaction.OrganicRule.Family,
                        generated: reaction.OrganicRule.Generated, organic: true) : null));
        }

        // Lower priorities run first. Reserve the reviewed catalogue's position.
        public void Register(IReactionRuleProvider provider)
        {
            if (provider == null) throw new ArgumentNullException(nameof(provider));
            if (provider.Priority <= 0 || providers.Exists(p => p.Name == provider.Name || p.Priority == provider.Priority))
                throw new ArgumentException("Use a unique provider name and positive, unused priority.");
            providers.Add(provider);
            providers.Sort((a, b) => a.Priority.CompareTo(b.Priority));
        }

        public bool TryResolve(ReactionEvaluationContext context, out ReactionRuleMatch match)
        {
            foreach (var provider in providers)
                if (provider.TryResolve(context, out match)) return true;
            match = null;
            return false;
        }

        private static ReactionRuleMatch Curated(ReactionEvaluationContext context)
        {
            foreach (var rule in DesktopChemistryDatabase.AllReactions)
                if (context.Grams.ContainsKey(rule.ReactantA) && context.Grams.ContainsKey(rule.ReactantB))
                    return new ReactionRuleMatch(rule);
            return null;
        }
    }
}
