using System;
using System.Collections.Generic;
using UnityEngine;

namespace ChemistryLab.Desktop
{
    public enum AudioBus
    {
        Master = 0,
        Music = 1,
        Sfx = 2,
        Ambience = 3,
        Ui = 4
    }

    /// <summary>
    /// Original procedural soundscape for the desktop lab.
    /// All waveforms are generated at runtime; the build ships without licensed audio files.
    /// </summary>
    public sealed class DesktopLabAudio : MonoBehaviour
    {
        private const int SampleRate = 22050;
        public const int ExpectedClips = 29;
        public const int ValidatedSignals = 16;

        private const string MutedKey = "chemistryLab.desktop.audioMuted";
        private const string VolumeKeyPrefix = "chemistryLab.desktop.vol.";

        // Base headroom gains tuned so the summed Master bus stays comfortably below 0 dBFS.
        private const float MusicBaseGain = 0.145f;
        private const float MusicFocusBaseGain = 0.125f;
        private const float AmbienceBaseGain = 0.120f;
        private const float MusicLoopDuration = 32f;
        private const float AmbienceLoopDuration = 8f;

        // Sidechain ducking: fast attack (~40 ms), smooth release (~600 ms), ~-12 dB dip.
        private const float DuckFloor = 0.25f;
        private const float DuckAttackRate = 6.5f;
        private const float DuckReleaseRate = 1.25f;

        private static readonly AudioBus[] AllBuses =
        {
            AudioBus.Master,
            AudioBus.Music,
            AudioBus.Sfx,
            AudioBus.Ambience
        };

        private readonly Dictionary<string, AudioClip> clips =
            new Dictionary<string, AudioClip>(StringComparer.Ordinal);

        private readonly Dictionary<AudioBus, float> busSliders =
            new Dictionary<AudioBus, float>();

        private AudioSource musicSource;
        private AudioSource musicFocusSource;
        private AudioSource ambienceSource;
        private AudioSource uiSource;
        private AudioSource sfxSource;
        private AudioSource alarmSource;
        private AudioSource warningTickSource;
        private AudioSource worldSource;
        private AudioSource handlingSource;
        private AudioSource footstepSource;
        private AudioSource incidentSource;

        private bool paused;
        private bool volumePrefsDirty;
        private float volumeSaveAt = -1f;
        private float nextHoverAt;
        private float nextWarningTickAt;
        private float incidentDuckTimer;
        private float duckGain = 1f;
        private float targetReactionIntensity;
        private float reactionPulseBoost;
        private float focusBlend;

        public bool IsMuted { get; private set; }
        public bool Ready { get; private set; }
        public int ClipCount { get { return clips.Count; } }

        public string StatusLabel
        {
            get
            {
                if (!Ready)
                {
                    return LabLocalization.Text("CHƯA SẴN SÀNG", "NOT READY");
                }

                return IsMuted
                    ? LabLocalization.Text("TẮT", "OFF")
                    : LabLocalization.Text("BẬT", "ON");
            }
        }

        public void Initialise()
        {
            IsMuted = PlayerPrefs.GetInt(MutedKey, 0) == 1;
            LoadBusVolumes();
            BuildLibrary();

            musicSource = CreateSource("Procedural Music", false, 0f);
            musicFocusSource = CreateSource("Procedural Music Focus", false, 0f);
            ambienceSource = CreateSource("Laboratory Ambience", false, 0f);
            uiSource = CreateSource("UI Feedback", false, 0f);
            sfxSource = CreateSource("Gameplay SFX", false, 0f);
            alarmSource = CreateSource("Safety Alarm", false, 0f);
            alarmSource.priority = 0;
            warningTickSource = CreateSource("Warning Tick", false, 0f);
            warningTickSource.priority = 16;
            worldSource = CreateSource("Reaction Audio", true, 7.5f);
            handlingSource = CreateSource("Glassware and samples", true, 7.5f);
            footstepSource = CreateSource("Footsteps", false, 0f);
            incidentSource = CreateSource("Incident response", true, 13f);
            incidentSource.priority = 0;

            musicSource.clip = clips["music"];
            musicSource.loop = true;
            musicFocusSource.clip = clips["music-focus"];
            musicFocusSource.loop = true;
            ambienceSource.clip = clips["ambience"];
            ambienceSource.loop = true;

            duckGain = 1f;
            focusBlend = 0f;
            ApplyBusVolumesImmediate();
            ApplyMute();

            // Both stems share a DSP start time and loop length. Seeking from Update
            // can introduce a click when the audio thread crosses a loop boundary.
            var musicStart = AudioSettings.dspTime + .1d;
            musicSource.PlayScheduled(musicStart);
            musicFocusSource.PlayScheduled(musicStart);
            ambienceSource.Play();
            Ready = clips.Count == ExpectedClips;
        }

        public float GetBusVolume(AudioBus bus)
        {
            if (bus == AudioBus.Ui) bus = AudioBus.Sfx;
            float value;
            if (busSliders.TryGetValue(bus, out value))
            {
                return value;
            }

            return LoadSingleBusVolume(bus);
        }

        public void SetBusVolume(AudioBus bus, float value01)
        {
            if (bus == AudioBus.Ui) bus = AudioBus.Sfx;
            if (float.IsNaN(value01) || float.IsInfinity(value01)) return;
            var clamped = Mathf.Clamp01(value01);
            busSliders[bus] = clamped;
            PlayerPrefs.SetFloat(GetVolumeKey(bus), clamped);
            volumePrefsDirty = true;
            volumeSaveAt = Time.unscaledTime + 0.45f;
            ApplyNonMusicBusVolumes();
        }

        private void FlushVolumePrefs()
        {
            if (!volumePrefsDirty) return;
            volumePrefsDirty = false;
            volumeSaveAt = -1f;
            PlayerPrefs.Save();
        }

        private void OnDisable() => FlushVolumePrefs();
        private void OnDestroy() => FlushVolumePrefs();
        private void OnApplicationQuit() => FlushVolumePrefs();

        public void SetReactionIntensity(float intensity01)
        {
            targetReactionIntensity = Mathf.Clamp01(intensity01);
        }

        private void Update()
        {
            if (volumePrefsDirty && volumeSaveAt >= 0f && Time.unscaledTime >= volumeSaveAt)
            {
                FlushVolumePrefs();
            }

            if (musicSource == null || ambienceSource == null)
            {
                return;
            }

            var dt = Time.unscaledDeltaTime;
            incidentDuckTimer = Mathf.Max(0f, incidentDuckTimer - dt);
            reactionPulseBoost = Mathf.MoveTowards(reactionPulseBoost, 0f, dt * 0.14f);

            var duckTarget = incidentDuckTimer > 0f ? DuckFloor : 1f;
            var duckRate = duckTarget < duckGain ? DuckAttackRate : DuckReleaseRate;
            duckGain = Mathf.MoveTowards(duckGain, duckTarget, dt * duckRate);

            var desiredFocus = Mathf.Max(targetReactionIntensity, reactionPulseBoost);
            var focusRate = desiredFocus > focusBlend ? 0.85f : 0.35f;
            focusBlend = Mathf.MoveTowards(focusBlend, desiredFocus, dt * focusRate);

            var masterGain = GetGain(AudioBus.Master);
            var musicBusGain = GetGain(AudioBus.Music);
            var ambienceBusGain = GetGain(AudioBus.Ambience);
            var sfxBusGain = masterGain * GetGain(AudioBus.Sfx);

            var pausedMusicMul = paused ? 0.44f : 1f;
            var pausedAmbienceMul = paused ? 0.56f : 1f;

            var musicTarget = MusicBaseGain * masterGain * musicBusGain * duckGain * pausedMusicMul;
            var focusTarget = MusicFocusBaseGain * masterGain * musicBusGain * duckGain * focusBlend * pausedMusicMul;
            var ambienceTarget = AmbienceBaseGain * masterGain * ambienceBusGain * duckGain * pausedAmbienceMul;

            if (masterGain <= 0.001f)
            {
                musicSource.volume = 0f;
                if (musicFocusSource != null) musicFocusSource.volume = 0f;
                ambienceSource.volume = 0f;
            }
            else
            {
                musicSource.volume = Mathf.MoveTowards(musicSource.volume, musicTarget, dt * 0.45f);
                if (musicFocusSource != null)
                {
                    musicFocusSource.volume = Mathf.MoveTowards(musicFocusSource.volume, focusTarget, dt * 0.45f);
                }
                ambienceSource.volume = Mathf.MoveTowards(ambienceSource.volume, ambienceTarget, dt * 0.35f);
            }

            if (worldSource != null) worldSource.volume = sfxBusGain * duckGain;
            if (handlingSource != null) handlingSource.volume = sfxBusGain * duckGain;

        }

        public void SetPaused(bool value, bool playPauseCue = false)
        {
            var wasPaused = paused;
            paused = value;
            if (value) FlushVolumePrefs();
            if (incidentSource == null) return;
            if (paused)
            {
                if (playPauseCue && !wasPaused && Ready && !IsMuted && Time.unscaledTime > 1.0f
                    && uiSource != null && clips.TryGetValue("pause", out var pauseClip))
                {
                    uiSource.PlayOneShot(pauseClip, 0.42f);
                }
                incidentSource.Pause();
                worldSource.Pause();
                handlingSource.Pause();
                footstepSource.Stop();
            }
            else
            {
                incidentSource.UnPause();
                worldSource.UnPause();
                handlingSource.UnPause();
            }
        }

        public void PlayInstabilityWarning(Vector3 position, bool critical)
        {
            PlayIncident(critical ? "instability-critical" : "instability-warning", position, critical ? 0.64f : 0.42f);
        }

        public void PlayLabExplosion(Vector3 position)
        {
            PlayIncident("vessel-failure", position, 0.78f);
        }

        public void PlayWarningTick(bool critical = false)
        {
            if (!Ready || IsMuted || warningTickSource == null) return;
            var minInterval = critical ? 0.42f : 0.90f;
            if (Time.unscaledTime < nextWarningTickAt) return;
            nextWarningTickAt = Time.unscaledTime + minInterval;

            warningTickSource.pitch = (critical ? 1.18f : 1.0f) * UnityEngine.Random.Range(0.95f, 1.05f);
            warningTickSource.PlayOneShot(
                clips["warning-tick"],
                (critical ? 0.36f : 0.24f) * UnityEngine.Random.Range(0.95f, 1.05f));
        }

        private void PlayIncident(string id, Vector3 position, float volume)
        {
            if (!Ready || IsMuted || incidentSource == null) return;
            incidentSource.transform.position = position;
            incidentSource.PlayOneShot(clips[id], volume);
            incidentDuckTimer = 2.3f;
        }

        public void ToggleMuted()
        {
            FlushVolumePrefs();
            IsMuted = !IsMuted;
            PlayerPrefs.SetInt(MutedKey, IsMuted ? 1 : 0);
            PlayerPrefs.Save();
            ApplyMute();

            if (!IsMuted)
            {
                PlayUi("ui-click", 0.62f);
            }
        }

        public void PlayUiHover()
        {
            if (Time.unscaledTime < nextHoverAt)
            {
                return;
            }

            nextHoverAt = Time.unscaledTime + 0.055f;
            PlayUi("ui-hover", 0.32f);
        }

        public void PlayUiClick()
        {
            PlayUi("ui-click", 0.56f);
        }

        public void PlayError()
        {
            PlaySfx("error", 0.48f);
        }

        public void PlayHazardAlarm()
        {
            incidentDuckTimer = 2.3f;
            if (!Ready || alarmSource == null || IsMuted || !clips.TryGetValue("hazard-alarm", out var clip)) return;
            alarmSource.PlayOneShot(clip, 0.72f);
        }

        public void PlaySamplePickup()
        {
            PlaySfx("pickup", 0.42f);
        }

        public void PlayShopBuy()
        {
            PlaySfx("shop-buy", 0.52f);
        }

        public void PlayBuildModule()
        {
            PlaySfx("build-module", 0.58f);
        }

        public void PlayMissionComplete()
        {
            PlaySfx("mission-complete", 0.56f);
        }

        public void PlayThermalAdjust(bool heating)
        {
            PlaySfx(heating ? "heat-up" : "cool-down", 0.40f);
        }

        public void PlayHeal()
        {
            PlaySfx("heal-recover", 0.50f);
        }

        public void PlayOrganicOpen()
        {
            PlaySfx("organic-open", 0.42f);
        }

        public void PlayPour(Vector3 position, bool solid = false)
        {
            PlayHandling(solid ? "grains" : "pour", position, solid ? 0.54f : 0.62f);
        }

        public void PlayTrayContact(Vector3 position)
        {
            PlayHandling("glass-contact", position, 0.48f);
        }

        public void PlayWash(Vector3 position)
        {
            PlayHandling("wash", position, 0.64f);
        }

        private void PlayHandling(string clip, Vector3 position, float gain)
        {
            if (!Ready || IsMuted || paused || handlingSource == null) return;
            handlingSource.transform.position = position;
            handlingSource.pitch = UnityEngine.Random.Range(0.95f, 1.05f);
            handlingSource.PlayOneShot(clips[clip], gain * UnityEngine.Random.Range(0.95f, 1.05f));
        }

        public void PlayFootstep(bool running, bool left, float strength)
        {
            if (!Ready || footstepSource == null || IsMuted)
            {
                return;
            }

            footstepSource.pitch = running
                ? UnityEngine.Random.Range(1.03f, 1.11f)
                : UnityEngine.Random.Range(0.94f, 1.04f);
            footstepSource.panStereo = left ? -0.11f : 0.11f;
            var gain = Mathf.Lerp(0.12f, running ? 0.37f : 0.27f, strength);
            footstepSource.PlayOneShot(clips["footstep"], gain * UnityEngine.Random.Range(0.95f, 1.05f));
        }

        public void PlayReaction(ReactionEffect effect, Vector3 position, float temperatureDelta)
        {
            var clipName = "reaction-colour";
            switch (effect)
            {
                case ReactionEffect.Heat:
                    clipName = "reaction-heat";
                    break;
                case ReactionEffect.Precipitate:
                    clipName = "reaction-precipitate";
                    break;
                case ReactionEffect.Gas:
                    clipName = "reaction-gas";
                    break;
            }

            var intensity = Mathf.Clamp01(0.48f + Mathf.Abs(temperatureDelta) / 34f);
            reactionPulseBoost = Mathf.Max(reactionPulseBoost, Mathf.Clamp01(0.55f + intensity * 0.45f));
            PlayWorld(clipName, position, intensity);
        }

        public static void ValidateSignalGenerationOrThrow()
        {
            var music = GenerateMusic(8f);
            var musicFocus = GenerateMusicFocus(8f);
            var ambience = GenerateAmbience(4f);
            var waveforms = new[]
            {
                music,
                musicFocus,
                ambience,
                GenerateUiClick(),
                GenerateFootstep(),
                GenerateGlassContact(),
                GenerateGrains(),
                GeneratePour(),
                GenerateReactionGas(),
                GenerateHazardAlarm(),
                GenerateInstability(true),
                GenerateFailure(),
                GenerateShopBuy(),
                GenerateBuildModule(),
                GenerateMissionComplete(),
                GenerateHeal()
            };

            if (waveforms.Length != ValidatedSignals)
            {
                throw new InvalidOperationException("Audio signal count mismatch.");
            }

            foreach (var samples in waveforms)
            {
                var peak = 0f;
                var energy = 0d;
                for (var index = 0; index < samples.Length; index++)
                {
                    var sample = samples[index];
                    if (float.IsNaN(sample) || float.IsInfinity(sample))
                    {
                        throw new InvalidOperationException("Procedural audio contains a non-finite sample.");
                    }

                    peak = Mathf.Max(peak, Mathf.Abs(sample));
                    energy += sample * sample;
                }

                if (peak > 1.001f || energy / samples.Length < 0.0000001d)
                {
                    throw new InvalidOperationException(
                        "Procedural audio signal is invalid. peak=" + peak + " energy=" + energy);
                }
            }

            // Confirm seamless loop boundaries on looping stems (no audible click/pop).
            ValidateLoopSeam("music", music, 0.05f);
            ValidateLoopSeam("music-focus", musicFocus, 0.05f);
            ValidateLoopSeam("ambience", ambience, 0.08f);
        }

        private static void ValidateLoopSeam(string name, float[] samples, float maxDelta)
        {
            var delta = Mathf.Abs(samples[samples.Length - 1] - samples[0]);
            if (delta > maxDelta)
            {
                throw new InvalidOperationException(
                    "Loop seam discontinuity on " + name + ": delta=" + delta);
            }
        }

        private void BuildLibrary()
        {
            AddClip("music", GenerateMusic(MusicLoopDuration));
            AddClip("music-focus", GenerateMusicFocus(MusicLoopDuration));
            AddClip("ambience", GenerateAmbience(AmbienceLoopDuration));
            AddClip("ui-hover", GenerateChime(880f, 0.055f, 0.16f));
            AddClip("ui-click", GenerateUiClick());
            AddClip("error", GenerateError());
            AddClip("hazard-alarm", GenerateHazardAlarm());
            AddClip("pickup", GeneratePickup());
            AddClip("glass-contact", GenerateGlassContact());
            AddClip("grains", GenerateGrains());
            AddClip("pour", GeneratePour());
            AddClip("wash", GenerateWash());
            AddClip("footstep", GenerateFootstep());
            AddClip("reaction-heat", GenerateReactionHeat());
            AddClip("reaction-precipitate", GenerateReactionPrecipitate());
            AddClip("reaction-gas", GenerateReactionGas());
            AddClip("reaction-colour", GenerateReactionColour());
            AddClip("pause", GenerateChime(440f, 0.18f, 0.3f));
            AddClip("instability-warning", GenerateInstability(false));
            AddClip("instability-critical", GenerateInstability(true));
            AddClip("vessel-failure", GenerateFailure());
            AddClip("shop-buy", GenerateShopBuy());
            AddClip("build-module", GenerateBuildModule());
            AddClip("mission-complete", GenerateMissionComplete());
            AddClip("warning-tick", GenerateWarningTick());
            AddClip("heat-up", GenerateThermalAdjust(true));
            AddClip("cool-down", GenerateThermalAdjust(false));
            AddClip("heal-recover", GenerateHeal());
            AddClip("organic-open", GenerateOrganicOpen());
        }

        private void LoadBusVolumes()
        {
            for (var i = 0; i < AllBuses.Length; i++)
            {
                var bus = AllBuses[i];
                busSliders[bus] = LoadSingleBusVolume(bus);
            }
        }

        private static float LoadSingleBusVolume(AudioBus bus)
        {
            var fallback = DefaultBusVolume(bus);
            var value = PlayerPrefs.GetFloat(GetVolumeKey(bus), fallback);
            return float.IsNaN(value) || float.IsInfinity(value) ? fallback : Mathf.Clamp01(value);
        }

        private static float DefaultBusVolume(AudioBus bus)
        {
            switch (bus)
            {
                case AudioBus.Master: return 1f;
                case AudioBus.Music: return 0.65f;
                case AudioBus.Sfx: return 0.85f;
                case AudioBus.Ambience: return 0.70f;
                default: return 1f;
            }
        }

        private static string GetVolumeKey(AudioBus bus)
        {
            return VolumeKeyPrefix + bus.ToString().ToLowerInvariant();
        }

        // Perceptual quadratic slider-to-gain mapping (0.5 -> 0.25 = -12 dB).
        private static float SliderToGain(float volume01)
        {
            return volume01 <= 0.001f ? 0f : Mathf.Pow(Mathf.Clamp01(volume01), 2f);
        }

        private float GetGain(AudioBus bus)
        {
            return SliderToGain(GetBusVolume(bus));
        }

        private void ApplyBusVolumesImmediate()
        {
            var masterGain = GetGain(AudioBus.Master);
            var musicGain = GetGain(AudioBus.Music);
            var ambienceGain = GetGain(AudioBus.Ambience);

            if (musicSource != null)
            {
                musicSource.volume = MusicBaseGain * masterGain * musicGain * duckGain;
            }
            if (musicFocusSource != null)
            {
                musicFocusSource.volume = MusicFocusBaseGain * masterGain * musicGain * duckGain * focusBlend;
            }
            if (ambienceSource != null)
            {
                ambienceSource.volume = AmbienceBaseGain * masterGain * ambienceGain;
            }

            ApplyNonMusicBusVolumes();
        }

        private void ApplyNonMusicBusVolumes()
        {
            var masterGain = GetGain(AudioBus.Master);
            var sfxGain = masterGain * GetGain(AudioBus.Sfx);

            // Fold UI clicks onto Master * Sfx so Settings has zero hidden/orphaned volume bus.
            if (uiSource != null) uiSource.volume = sfxGain * 0.78f;
            if (sfxSource != null) sfxSource.volume = sfxGain;
            if (alarmSource != null) alarmSource.volume = sfxGain;
            if (warningTickSource != null) warningTickSource.volume = sfxGain;
            if (worldSource != null) worldSource.volume = sfxGain * duckGain;
            if (handlingSource != null) handlingSource.volume = sfxGain * duckGain;
            if (footstepSource != null) footstepSource.volume = sfxGain;
            if (incidentSource != null) incidentSource.volume = sfxGain;
        }

        private void PlaySfx(string id, float volume)
        {
            AudioClip clip;
            if (!Ready || sfxSource == null || IsMuted || !clips.TryGetValue(id, out clip))
            {
                return;
            }
            sfxSource.pitch = 1f;
            sfxSource.PlayOneShot(clip, volume);
        }

        private void AddClip(string id, float[] samples)
        {
            var clip = AudioClip.Create(
                "Chemistry Lab · " + id,
                samples.Length,
                1,
                SampleRate,
                false);
            if (!clip.SetData(samples, 0))
            {
                throw new InvalidOperationException("Could not initialise procedural audio clip: " + id);
            }

            clips.Add(id, clip);
        }

        private AudioSource CreateSource(string sourceName, bool spatial, float maxDistance)
        {
            var sourceObject = new GameObject(sourceName);
            sourceObject.transform.SetParent(transform, false);
            var source = sourceObject.AddComponent<AudioSource>();
            source.playOnAwake = false;
            source.dopplerLevel = 0f;
            source.spatialBlend = spatial ? 0.92f : 0f;
            source.rolloffMode = AudioRolloffMode.Logarithmic;
            source.minDistance = 0.8f;
            source.maxDistance = spatial ? maxDistance : 500f;
            return source;
        }

        private void ApplyMute()
        {
            foreach (var source in GetComponentsInChildren<AudioSource>(true))
            {
                source.mute = IsMuted;
            }
        }

        private void PlayUi(string id, float volume)
        {
            AudioClip clip;
            if (!Ready || uiSource == null || IsMuted || !clips.TryGetValue(id, out clip))
            {
                return;
            }

            uiSource.pitch = 1f;
            uiSource.PlayOneShot(clip, volume);
        }

        private void PlayWorld(string id, Vector3 position, float volume)
        {
            AudioClip clip;
            if (!Ready || worldSource == null || IsMuted || !clips.TryGetValue(id, out clip))
            {
                return;
            }

            worldSource.transform.position = position;
            worldSource.pitch = UnityEngine.Random.Range(0.95f, 1.05f);
            worldSource.PlayOneShot(clip, Mathf.Clamp01(volume) * UnityEngine.Random.Range(0.95f, 1.05f));
        }

        // Exact integer cycle count across loop duration guarantees click-free seam wrapping.
        private static float QuantizeFreq(float hz, float duration)
        {
            return Mathf.Max(1f, Mathf.Round(hz * duration)) / duration;
        }

        // 4 chords: Cmaj9 -> Am9 -> Fmaj7 -> G6 (warm felt-pad / Rhodes-like voicing).
        private static readonly float[][] ChordPads =
        {
            new[] { 65.41f, 130.81f, 196.00f, 246.94f, 293.66f, 329.63f }, // Cmaj9
            new[] { 55.00f, 110.00f, 164.81f, 196.00f, 246.94f, 261.63f }, // Am9
            new[] { 87.31f, 130.81f, 164.81f, 220.00f, 261.63f, 329.63f }, // Fmaj7
            new[] { 49.00f, 98.00f, 146.83f, 164.81f, 246.94f, 293.66f }   // G6
        };

        private static readonly float[][] ChordArps =
        {
            new[] { 523.25f, 659.25f, 587.33f, 783.99f }, // C5 E5 D5 G5
            new[] { 493.88f, 523.25f, 659.25f, 587.33f }, // B4 C5 E5 D5
            new[] { 440.00f, 523.25f, 659.25f, 523.25f }, // A4 C5 E5 C5
            new[] { 392.00f, 493.88f, 587.33f, 659.25f }  // G4 B4 D5 E5
        };

        private static float[] GenerateMusic(float duration)
        {
            var loopLen = Mathf.Max(1, Mathf.RoundToInt(duration * SampleRate));
            var fadeSamples = Mathf.Min(loopLen / 16, Mathf.RoundToInt(0.18f * SampleRate));
            var raw = new float[loopLen + fadeSamples];
            var chordCount = ChordPads.Length;
            var chordDuration = duration / chordCount;
            var fadeDuration = Mathf.Min(1.2f, chordDuration * 0.22f);

            for (var index = 0; index < raw.Length; index++)
            {
                var t = index / (float)SampleRate;
                var posInLoop = t / chordDuration;
                var chordIdx = Mathf.FloorToInt(posInLoop) % chordCount;
                var localT = t - Mathf.FloorToInt(posInLoop) * chordDuration;

                var env = SmoothChordEnvelope(localT, chordDuration, fadeDuration);
                var breath = 0.86f + 0.14f * Mathf.Sin(2f * Mathf.PI * t / chordDuration);

                var pad = SynthesizeChordPad(ChordPads[chordIdx], t, duration);
                // Crossfade smoothly with neighboring chord across the boundary.
                var crossfade = 0f;
                if (localT < fadeDuration)
                {
                    var prevIdx = (chordIdx + chordCount - 1) % chordCount;
                    var w = 0.5f * (1f - localT / fadeDuration);
                    crossfade = SynthesizeChordPad(ChordPads[prevIdx], t, duration) * w;
                }
                else if (localT > chordDuration - fadeDuration)
                {
                    var nextIdx = (chordIdx + 1) % chordCount;
                    var w = 0.5f * (1f - (chordDuration - localT) / fadeDuration);
                    crossfade = SynthesizeChordPad(ChordPads[nextIdx], t, duration) * w;
                }

                raw[index] = SoftClip((pad * env + crossfade) * breath * 0.68f);
            }

            return FoldCircularLoop(raw, loopLen, fadeSamples);
        }

        private static float SynthesizeChordPad(float[] notes, float t, float duration)
        {
            var sum = 0f;
            for (var n = 0; n < notes.Length; n++)
            {
                var f = QuantizeFreq(notes[n], duration);
                var weight = n == 0 ? 0.26f : n == 1 ? 0.18f : 0.115f;
                var tone = Mathf.Sin(2f * Mathf.PI * f * t)
                    + (n < 3 ? 0.18f : 0.08f) * Mathf.Sin(2f * Mathf.PI * (f * 2f) * t);
                sum += tone * weight;
            }
            return sum;
        }

        // Synchronized crystalline marimba/glass layer faded in smoothly during active reactions.
        private static float[] GenerateMusicFocus(float duration)
        {
            var loopLen = Mathf.Max(1, Mathf.RoundToInt(duration * SampleRate));
            var fadeSamples = Mathf.Min(loopLen / 16, Mathf.RoundToInt(0.18f * SampleRate));
            var raw = new float[loopLen + fadeSamples];
            var chordCount = ChordArps.Length;
            var chordDuration = duration / chordCount;
            var stepsPerChord = 8;
            var stepDuration = chordDuration / stepsPerChord;

            for (var index = 0; index < raw.Length; index++)
            {
                var t = index / (float)SampleRate;
                var posInLoop = t / chordDuration;
                var chordIdx = Mathf.FloorToInt(posInLoop) % chordCount;
                var localT = t - Mathf.FloorToInt(posInLoop) * chordDuration;
                var stepIdx = Mathf.Clamp((int)(localT / stepDuration), 0, stepsPerChord - 1);
                var stepT = localT - stepIdx * stepDuration;

                var arpNotes = ChordArps[chordIdx];
                var noteHz = QuantizeFreq(arpNotes[stepIdx % arpNotes.Length], duration);
                var attack = Mathf.Clamp01(stepT / 0.018f);
                var decay = Mathf.Exp(-stepT * 4.2f);
                var marimba = (Mathf.Sin(2f * Mathf.PI * noteHz * t)
                    + 0.28f * Mathf.Sin(2f * Mathf.PI * noteHz * 2f * t) * Mathf.Exp(-stepT * 9f)
                    + 0.09f * Mathf.Sin(2f * Mathf.PI * noteHz * 3f * t) * Mathf.Exp(-stepT * 14f))
                    * attack * decay * 0.34f;

                // Soft octave harmonic shimmer locked to the chord.
                var shimmerHz = QuantizeFreq(ChordPads[chordIdx][4] * 2f, duration);
                var shimmerEnv = SmoothChordEnvelope(localT, chordDuration, chordDuration * 0.25f);
                var shimmer = Mathf.Sin(2f * Mathf.PI * shimmerHz * t) * shimmerEnv * 0.075f;

                raw[index] = SoftClip(marimba + shimmer);
            }

            return FoldCircularLoop(raw, loopLen, fadeSamples);
        }

        private static float SmoothChordEnvelope(float localT, float chordDuration, float fadeDuration)
        {
            if (localT < fadeDuration)
            {
                return 0.5f + 0.5f * (localT / fadeDuration);
            }
            if (localT > chordDuration - fadeDuration)
            {
                return 0.5f + 0.5f * ((chordDuration - localT) / fadeDuration);
            }
            return 1f;
        }

        // Exact circular crossfade: raw[loopLen] lands directly on output[0], guaranteeing
        // sample-level continuity across the loop seam before blending back into raw[fadeSamples].
        private static float[] FoldCircularLoop(float[] raw, int loopLen, int fadeSamples)
        {
            var output = new float[loopLen];
            Array.Copy(raw, 0, output, 0, loopLen);
            if (fadeSamples <= 1 || fadeSamples >= loopLen) return output;

            for (var i = 0; i < fadeSamples; i++)
            {
                var blend = i / (float)fadeSamples;
                var smooth = 0.5f - 0.5f * Mathf.Cos(blend * Mathf.PI);
                output[i] = Mathf.Lerp(raw[loopLen + i], raw[i], smooth);
            }
            return output;
        }

        // Clean warm HVAC hum + faint glass room air, zero harsh hiss, seamless loop.
        private static float[] GenerateAmbience(float duration)
        {
            var loopLen = Mathf.Max(1, Mathf.RoundToInt(duration * SampleRate));
            var fadeSamples = Mathf.Min(loopLen / 8, Mathf.RoundToInt(0.35f * SampleRate));
            var raw = new float[loopLen + fadeSamples];
            var stage1 = 0f;
            var stage2 = 0f;
            var hvac1 = QuantizeFreq(48f, duration);
            var hvac2 = QuantizeFreq(96f, duration);
            var roomMode = QuantizeFreq(144f, duration);

            for (var index = 0; index < raw.Length; index++)
            {
                var t = index / (float)SampleRate;
                stage1 = Mathf.Lerp(stage1, SignedNoise(index, 7309), 0.012f);
                stage2 = Mathf.Lerp(stage2, stage1, 0.045f);
                var fan = Mathf.Sin(2f * Mathf.PI * hvac1 * t) * 0.072f
                    + Mathf.Sin(2f * Mathf.PI * hvac2 * t) * 0.022f
                    + Mathf.Sin(2f * Mathf.PI * roomMode * t) * 0.009f;
                raw[index] = SoftClip(fan + stage2 * 0.14f);
            }

            return FoldCircularLoop(raw, loopLen, fadeSamples);
        }

        private static float[] GenerateShopBuy()
        {
            var samples = NewBuffer(0.30f);
            for (var index = 0; index < samples.Length; index++)
            {
                var t = index / (float)SampleRate;
                var n1 = Mathf.Sin(2f * Mathf.PI * 659.25f * t) * Mathf.Exp(-t * 16f) * Mathf.Clamp01(t * 200f);
                var t2 = Mathf.Max(0f, t - 0.085f);
                var n2 = t >= 0.085f
                    ? (Mathf.Sin(2f * Mathf.PI * 987.77f * t2) + 0.25f * Mathf.Sin(2f * Mathf.PI * 1975.53f * t2))
                      * Mathf.Exp(-t2 * 13f) * Mathf.Clamp01(t2 * 220f)
                    : 0f;
                samples[index] = SoftClip((n1 * 0.34f + n2 * 0.38f));
            }
            return samples;
        }

        private static float[] GenerateBuildModule()
        {
            var samples = NewBuffer(0.38f);
            for (var index = 0; index < samples.Length; index++)
            {
                var t = index / (float)SampleRate;
                var click = (Mathf.Sin(2f * Mathf.PI * 180f * t) * 0.42f + SignedNoise(index, 419) * 0.16f)
                    * Mathf.Exp(-t * 48f) * Mathf.Clamp01(t * 300f);
                var t2 = Mathf.Max(0f, t - 0.07f);
                var chime = t >= 0.07f
                    ? (Mathf.Sin(2f * Mathf.PI * 392.00f * t2) * 0.26f
                       + Mathf.Sin(2f * Mathf.PI * 587.33f * t2) * 0.22f)
                      * Mathf.Exp(-t2 * 8.5f) * Mathf.Clamp01(t2 * 180f)
                    : 0f;
                samples[index] = SoftClip(click + chime);
            }
            return samples;
        }

        private static float[] GenerateMissionComplete()
        {
            var notes = new[] { 523.25f, 659.25f, 783.99f, 1046.50f };
            var samples = NewBuffer(0.78f);
            for (var index = 0; index < samples.Length; index++)
            {
                var t = index / (float)SampleRate;
                var sum = 0f;
                for (var n = 0; n < notes.Length; n++)
                {
                    var onset = n * 0.095f;
                    if (t < onset) continue;
                    var nt = t - onset;
                    var env = Mathf.Clamp01(nt * 180f) * Mathf.Exp(-nt * (n == 3 ? 4.2f : 7.5f));
                    var freq = notes[n];
                    sum += (Mathf.Sin(2f * Mathf.PI * freq * nt)
                        + 0.24f * Mathf.Sin(2f * Mathf.PI * freq * 2f * nt)) * env * 0.22f;
                }
                samples[index] = SoftClip(sum);
            }
            return samples;
        }

        private static float[] GenerateWarningTick()
        {
            var samples = NewBuffer(0.068f);
            var filtered = 0f;
            for (var index = 0; index < samples.Length; index++)
            {
                var t = index / (float)SampleRate;
                filtered = Mathf.Lerp(filtered, SignedNoise(index, 921), 0.35f);
                var env = Mathf.Clamp01(t * 420f) * Mathf.Exp(-t * 58f);
                var tone = Mathf.Sin(2f * Mathf.PI * 1040f * t) * 0.42f + filtered * 0.14f;
                samples[index] = SoftClip(tone * env);
            }
            return samples;
        }

        private static float[] GenerateThermalAdjust(bool heating)
        {
            var samples = NewBuffer(0.22f);
            var filtered = 0f;
            for (var index = 0; index < samples.Length; index++)
            {
                var t = index / (float)SampleRate;
                filtered = Mathf.Lerp(filtered, SignedNoise(index, heating ? 311 : 617), heating ? 0.09f : 0.18f);
                var env = Mathf.Sin(Mathf.PI * Mathf.Clamp01(t / 0.22f));
                var startHz = heating ? 310f : 620f;
                var endHz = heating ? 520f : 330f;
                var freq = Mathf.Lerp(startHz, endHz, t / 0.22f);
                var tone = Mathf.Sin(2f * Mathf.PI * freq * t) * 0.28f;
                var air = filtered * (heating ? 0.18f : 0.14f);
                samples[index] = SoftClip((tone + air) * env);
            }
            return samples;
        }

        private static float[] GenerateHeal()
        {
            var samples = NewBuffer(0.62f);
            for (var index = 0; index < samples.Length; index++)
            {
                var t = index / (float)SampleRate;
                var env = Mathf.Sin(Mathf.PI * Mathf.Clamp01(t / 0.62f)) * Mathf.Exp(-t * 2.2f);
                var warm = Mathf.Sin(2f * Mathf.PI * 392.00f * t) * 0.24f
                    + Mathf.Sin(2f * Mathf.PI * 493.88f * t) * 0.20f
                    + Mathf.Sin(2f * Mathf.PI * 587.33f * t) * 0.18f;
                var t2 = Mathf.Max(0f, t - 0.16f);
                var sparkle = t >= 0.16f
                    ? Mathf.Sin(2f * Mathf.PI * 783.99f * t2) * Mathf.Exp(-t2 * 7f) * 0.22f
                    : 0f;
                samples[index] = SoftClip(warm * env + sparkle);
            }
            return samples;
        }

        private static float[] GenerateOrganicOpen()
        {
            var samples = NewBuffer(0.18f);
            var filtered = 0f;
            for (var index = 0; index < samples.Length; index++)
            {
                var t = index / (float)SampleRate;
                filtered = Mathf.Lerp(filtered, SignedNoise(index, 2407), 0.22f);
                var env = Mathf.Clamp01(t * 220f) * Mathf.Exp(-t * 20f);
                var glass = Mathf.Sin(2f * Mathf.PI * 740f * t) * 0.24f
                    + Mathf.Sin(2f * Mathf.PI * 1110f * t) * 0.12f;
                samples[index] = SoftClip((glass + filtered * 0.18f) * env);
            }
            return samples;
        }

        private static float[] GenerateInstability(bool critical)
        {
            var samples = NewBuffer(critical ? 0.91f : 0.76f);
            var previous = 0f;
            for (var i = 0; i < samples.Length; i++)
            {
                var time = (float)i / SampleRate;
                previous = Mathf.Lerp(previous, SignedNoise(i, 119), 0.15f);
                var cadence = 0.38f + 0.62f * Mathf.Pow(Mathf.Abs(Mathf.Sin(time * (critical ? 28f : 16f))), 3f);
                var envelope = Mathf.Min(1f, time * 24f) * Mathf.Clamp01((samples.Length - i) / (SampleRate * 0.12f));
                samples[i] = SoftClip((previous * 0.55f + Mathf.Sin(time * (640f + time * 540f)) * 0.24f) * cadence * envelope);
            }
            return samples;
        }

        private static float[] GenerateFailure()
        {
            var samples = NewBuffer(2.35f);
            var low = 0f;
            for (var i = 0; i < samples.Length; i++)
            {
                var time = (float)i / SampleRate;
                var noise = SignedNoise(i, 831);
                low = Mathf.Lerp(low, noise, 0.08f);
                var impact = (Mathf.Sin(2f * Mathf.PI * time * (64f - 14f * time)) * 0.66f + low * 0.49f)
                    * Mathf.Exp(-time * 10f) * Mathf.Min(1f, time * 130f);
                var glass = (noise - low) * (0.38f + 0.25f * Mathf.Sin(time * 2900f)) * Mathf.Exp(-time * 15f);
                var alarmTime = Mathf.Max(0f, time - 0.24f);
                var alarm = Mathf.Sin(2f * Mathf.PI * (690f * alarmTime + 17f * Mathf.Sin(alarmTime * 4.2f)))
                    * 0.23f * Mathf.Clamp01(alarmTime * 12f) * Mathf.Clamp01((2.3f - time) * 4f);
                samples[i] = SoftClip(impact + glass + alarm);
            }
            return samples;
        }

        private static float[] GenerateUiClick()
        {
            var samples = NewBuffer(0.095f);
            for (var index = 0; index < samples.Length; index++)
            {
                var t = index / (float)SampleRate;
                var envelope = Mathf.Exp(-t * 38f);
                samples[index] = SoftClip(
                    (Mathf.Sin(2f * Mathf.PI * 620f * t) * 0.38f
                     + Mathf.Sin(2f * Mathf.PI * 930f * t) * 0.18f) * envelope);
            }

            return samples;
        }

        private static float[] GenerateChime(float frequency, float duration, float gain)
        {
            var samples = NewBuffer(duration);
            for (var index = 0; index < samples.Length; index++)
            {
                var t = index / (float)SampleRate;
                var envelope = Mathf.Sin(Mathf.PI * Mathf.Clamp01(t / duration))
                    * Mathf.Exp(-t * 7f);
                samples[index] = SoftClip(
                    (Mathf.Sin(2f * Mathf.PI * frequency * t)
                     + 0.3f * Mathf.Sin(2f * Mathf.PI * frequency * 2f * t))
                    * gain * envelope);
            }

            return samples;
        }

        private static float[] GenerateError()
        {
            var samples = NewBuffer(0.24f);
            for (var index = 0; index < samples.Length; index++)
            {
                var t = index / (float)SampleRate;
                var envelope = Mathf.Exp(-t * 9f);
                var frequency = t < 0.1f ? 230f : 185f;
                samples[index] = SoftClip(Mathf.Sin(2f * Mathf.PI * frequency * t) * envelope * 0.36f);
            }

            return samples;
        }

        private static float[] GenerateHazardAlarm()
        {
            var samples = NewBuffer(0.72f);
            for (var index = 0; index < samples.Length; index++)
            {
                var t = index / (float)SampleRate;
                var pulse = (int)(t / 0.12f) % 2 == 0 ? 1f : 0.18f;
                var envelope = Mathf.Sin(Mathf.PI * Mathf.Clamp01(t / 0.72f));
                var tone = Mathf.Sin(2f * Mathf.PI * 880f * t)
                    + 0.38f * Mathf.Sin(2f * Mathf.PI * 1760f * t);
                samples[index] = SoftClip(tone * pulse * envelope * 0.34f);
            }

            return samples;
        }

        private static float[] GeneratePickup()
        {
            var samples = NewBuffer(0.28f);
            for (var index = 0; index < samples.Length; index++)
            {
                var t = index / (float)SampleRate;
                var envelope = Mathf.Exp(-t * 8f);
                var tone = Mathf.Sin(2f * Mathf.PI * (520f + t * 620f) * t);
                samples[index] = SoftClip(tone * envelope * 0.32f);
            }

            return samples;
        }

        private static float[] GenerateGlassContact()
        {
            var samples = NewBuffer(0.22f);
            for (var i = 0; i < samples.Length; i++)
            {
                var t = (float)i / SampleRate;
                var tap = (0.32f * Mathf.Sin(2f * Mathf.PI * 248f * t) + 0.16f * SignedNoise(i, 51)) * Mathf.Exp(-95f * t);
                var ring = 0.21f * Mathf.Sin(2f * Mathf.PI * 1530f * t) + 0.09f * Mathf.Sin(2f * Mathf.PI * 2465f * t);
                samples[i] = SoftClip(tap + ring * Mathf.Exp(-29f * t));
            }
            return samples;
        }

        private static float[] GenerateGrains()
        {
            var samples = NewBuffer(0.47f);
            for (var n = 0; n < 68; n++)
            {
                var offset = (int)((n + 0.42f * SignedNoise(n, 137) + 0.5f) * SampleRate * 0.006f);
                var frequency = 1420f + 720f * SignedNoise(n, 77);
                var gain = 0.16f * Mathf.Sin(Mathf.PI * (n + 1) / 69f);
                for (var j = 0; j < SampleRate / 30; j++)
                {
                    var t = (float)j / SampleRate;
                    samples[offset + j] += gain * (Mathf.Sin(t * 2f * Mathf.PI * frequency)
                        + 0.8f * SignedNoise(offset + j, 327)) * Mathf.Exp(-210f * t);
                }
            }
            return samples;
        }

        private static float[] GeneratePour()
        {
            var samples = NewBuffer(0.72f);
            var filteredNoise = 0f;
            for (var index = 0; index < samples.Length; index++)
            {
                var t = index / (float)SampleRate;
                filteredNoise = Mathf.Lerp(filteredNoise, SignedNoise(index, 1193), 0.2f);
                var envelope = Mathf.Sin(Mathf.PI * Mathf.Clamp01(t / 0.72f));
                var bubble = Mathf.Sin(2f * Mathf.PI * (130f + 45f * Mathf.Sin(t * 21f)) * t) * 0.08f;
                samples[index] = SoftClip((filteredNoise * 0.3f + bubble) * envelope);
            }

            return samples;
        }

        private static float[] GenerateWash()
        {
            var samples = NewBuffer(1.05f);
            var filteredNoise = 0f;
            for (var index = 0; index < samples.Length; index++)
            {
                var t = index / (float)SampleRate;
                filteredNoise = Mathf.Lerp(filteredNoise, SignedNoise(index, 4021), 0.3f);
                var envelope = Mathf.Sin(Mathf.PI * Mathf.Clamp01(t / 1.05f));
                var water = filteredNoise * 0.35f
                    + Mathf.Sin(2f * Mathf.PI * 780f * t) * 0.025f;
                samples[index] = SoftClip(water * envelope);
            }

            return samples;
        }

        private static float[] GenerateFootstep()
        {
            var samples = NewBuffer(0.2f);
            for (var index = 0; index < samples.Length; index++)
            {
                var t = index / (float)SampleRate;
                var envelope = Mathf.Exp(-t * 24f);
                var thump = Mathf.Sin(2f * Mathf.PI * (92f - t * 110f) * t) * 0.44f;
                var heel = SignedNoise(index, 9187) * Mathf.Exp(-t * 82f) * 0.17f;
                var toe = Mathf.Max(0f, t - 0.045f);
                var scuff = (0.11f * SignedNoise(index, 779) + 0.13f * Mathf.Sin(2f * Mathf.PI * 177f * toe))
                    * Mathf.Min(1f, toe * 150f) * Mathf.Exp(-toe * 32f);
                samples[index] = SoftClip(thump * envelope + heel + scuff);
            }

            return samples;
        }

        private static float[] GenerateReactionHeat()
        {
            var samples = NewBuffer(1.15f);
            var filteredNoise = 0f;
            for (var index = 0; index < samples.Length; index++)
            {
                var t = index / (float)SampleRate;
                filteredNoise = Mathf.Lerp(filteredNoise, SignedNoise(index, 6211), 0.08f);
                var envelope = Mathf.Sin(Mathf.PI * Mathf.Clamp01(t / 1.15f));
                var rumble = Mathf.Sin(2f * Mathf.PI * (74f + t * 24f) * t) * 0.18f;
                samples[index] = SoftClip((filteredNoise * 0.25f + rumble) * envelope);
            }

            return samples;
        }

        private static float[] GenerateReactionPrecipitate()
        {
            var samples = NewBuffer(0.92f);
            for (var index = 0; index < samples.Length; index++)
            {
                var t = index / (float)SampleRate;
                var envelope = Mathf.Exp(-t * 3.2f);
                var grains = SignedNoise(index, 2887) * (0.04f + 0.18f * Mathf.Abs(Mathf.Sin(t * 37f)));
                var clink = Mathf.Sin(2f * Mathf.PI * 360f * t) * 0.12f;
                samples[index] = SoftClip((grains + clink) * envelope);
            }

            return samples;
        }

        private static float[] GenerateReactionGas()
        {
            var samples = NewBuffer(1.25f);
            var filteredNoise = 0f;
            for (var index = 0; index < samples.Length; index++)
            {
                var t = index / (float)SampleRate;
                filteredNoise = Mathf.Lerp(filteredNoise, SignedNoise(index, 5573), 0.24f);
                var envelope = Mathf.Sin(Mathf.PI * Mathf.Clamp01(t / 1.25f));
                var bubbles = Mathf.Sin(
                    2f * Mathf.PI * (180f + 70f * Mathf.Sin(2f * Mathf.PI * 5f * t)) * t) * 0.09f;
                samples[index] = SoftClip((filteredNoise * 0.34f + bubbles) * envelope);
            }

            return samples;
        }

        private static float[] GenerateReactionColour()
        {
            var samples = NewBuffer(0.82f);
            for (var index = 0; index < samples.Length; index++)
            {
                var t = index / (float)SampleRate;
                var envelope = Mathf.Sin(Mathf.PI * Mathf.Clamp01(t / 0.82f));
                var shimmer = Mathf.Sin(2f * Mathf.PI * 440f * t)
                    + 0.46f * Mathf.Sin(2f * Mathf.PI * 660f * t)
                    + 0.2f * Mathf.Sin(2f * Mathf.PI * 990f * t);
                samples[index] = SoftClip(shimmer * envelope * 0.19f);
            }

            return samples;
        }

        private static float[] NewBuffer(float duration)
        {
            return new float[Mathf.Max(1, Mathf.RoundToInt(duration * SampleRate))];
        }

        private static float SignedNoise(int index, int seed)
        {
            unchecked
            {
                var value = (uint)(index + seed);
                value ^= value << 13;
                value ^= value >> 17;
                value ^= value << 5;
                return (value / (float)uint.MaxValue) * 2f - 1f;
            }
        }

        private static float SoftClip(float sample)
        {
            return Mathf.Clamp(sample / (1f + Mathf.Abs(sample)), -0.96f, 0.96f);
        }
    }
}
