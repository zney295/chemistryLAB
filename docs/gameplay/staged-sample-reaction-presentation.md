# Staged sample and reaction presentation contract

## Physical interaction sequence

The desktop game no longer transfers a chemical directly from the first-person
hand into a reaction vessel.

1. Aim at a source bottle and press **E** to hold a measured sample.
2. Aim at the preparation tray beside the intended vessel and press **E**.
3. The hand becomes empty and a bottle appears physically on that tray.
4. Aim at the vessel and press **E** to load the staged sample.
5. The staged bottle disappears only after a successful, in-range transfer.

Pressing E on the preparation tray again while the hand is empty retrieves the
staged sample. Each workbench and fume-hood vessel owns an independent tray, so
a sample staged at one station cannot be loaded remotely into the other.

The glove reaches for a measured sample, closes around the bottle and opens
when placing it. After a successful load the stand tips the bottle for a
0.46-second feed of grains or liquid. The leading edge triggers surface waves,
the optical change and any reaction sound. Gas samples transfer directly from
the tray without a simulated liquid stream. Washing runs the tap briefly.
Interrupting these animations preserves the accepted gameplay state.

## Reaction presentation

When the newly loaded ingredient resolves to a reaction:

- reaction audio and the committed optical profile drive the presentation;
- a 1.53-second mixing phase disperses the incoming sample, followed by concentration-
  dependent attenuation and the colour of the dissolved products and excess
  reagents;
- undissolved reactants occupy the flask bottom and shrink as they are
  consumed; displacement products can coat a remaining metal fragment;
- suspended particles settle at a rate determined by their morphology and
  effective density; the deposit has its own colour;
- gas bubbles rise inside the liquid, nucleating at solid surfaces when
  applicable, and break at the meniscus; reviewed coloured gases and solid
  aerosols can appear in the headspace and follow the hood airflow;
- hot or strongly exothermic contents can create condensation on the upper
  glass and faint thermal haze above the mouth; colourless gases use bubbles
  and the existing safety HUD;
- the first-person arms are hidden temporarily;
- the camera frames the stream before easing to a 42-degree close view about
  0.29 m from a focus point that tracks the fill level. The equation fades in
  during this second move. Skip stays available throughout;
- a framed slate board above the flask shows the balanced `ReactionOutcome.Equation`
  in up to 57 reference pixels;
- the inspector resumes its previous open or closed state when the board is dismissed;
- the board shows temperature, concentration, pH, rate, catalyst, and
  observed phenomenon from the outcome that drove the simulation;
- **Space**, **E**, or **Esc** skips the close view and restores the exact
  original local camera transform and field of view.

Reduced-motion mode shows the equation board immediately with the camera held
stationary. It skips the bottle, dispenser, wave and tap animations and uses
static hand poses. Precision walking remains available without a camera dip.
Recorded reactions can be reopened on the larger board in the Discovery journal.
It also changes liquid colour immediately and lowers VFX emission while keeping
gas, precipitate, and fume states visible. Cleaning the vessel clears all
particles and sediment. These visuals read the committed `ReactionOutcome` and
do not change reaction or safety calculations.

The solution mesh follows the inner envelope of the flask. Fill height
integrates that shape against the outcome volume. A narrow meniscus makes the
surface readable. Colour development uses the committed completion-time
estimate with a 0.75-second minimum. The final `liquid.sharedMaterial.color`
equals `ReactionOutcome.VisualProfile.Solution.EndColor`. Sediment persists
after collection. Each vessel owns its mesh, material, timer and particle
buffer. Cleanup clears the visible state in both vessels.

Pause freezes the shader clock, particles, colour development, sediment
growth and camera easing through scaled time. Reduced Motion lowers emission
and travel speed, holds the liquid surface still and shows the final
solution and sediment colours immediately. Enabling it during a close view
restores the original camera state. The phase data and shader details are
described in the [modern lab visual upgrade](modern-lab-visual-upgrade.md).

## Runtime invariants

- A held sample cannot be added to any vessel.
- A staged sample cannot be loaded outside the normal station reach.
- A failed or remote load leaves the staged sample on its tray.
- No chemistry is evaluated merely by holding or placing a sample.
- The equation display does not maintain separate chemistry data; it renders
  the same outcome returned by `ReactionSimulator`.
- Product collection remains a separate action after the reaction.

The desktop smoke report verifies these constraints with
`samplePlacementFlowVerified`, `reactionEquationPresentationVerified`, and
`reactionCameraVerified`.

## Bounded reaction lifecycle (schema 2.0)

Each vessel commits at most one reaction between cleanups. Loading, heating and dilution share the same transition and apply safety, presentation and mission consequences once. After commitment, collect the primary product once, then use the sink before further additions or condition changes. Cleanup clears both vessels.

Recorded inputs remain visible after collection. The signed difference between recorded input mass and collected product is bookkeeping, not a complete solvent/byproduct conservation model. Sequential reactions in residual mixtures are not implemented. A staged inventory sample whose batch was depleted elsewhere is rejected without removing the tray sample or adding material to the vessel.

The extended smoke assertions are `staleBatchLoadBlockedVerified`, `conditionCommitVerified`, and `onceOnlyCollectionVerified`. Their presence in source is not a test result; inspect the current runtime smoke report.
