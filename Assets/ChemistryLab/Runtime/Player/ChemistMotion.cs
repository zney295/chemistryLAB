using UnityEngine;

namespace ChemistryLab.Desktop
{
    public sealed partial class FirstPersonChemistController
    {
        private const float CarefulSpeed = .92f;
        private const float Acceleration = 21f;
        private const float Braking = 43f;
        // Draw the first-person rig closer along the same camera rays. This keeps the
        // gloves inside the capsule even when looking down over the workbench.
        private const float RigScale = .245f;
        private Vector3 planarVelocity;
        private Vector2 bodyFollow, turnFollow;
        private float stride, gait, sprintBlend, breath, impact, carry, precision, lean;
        private ChemistGrip glove, leftGlove;
        private Vector3 lag, lagVelocity, settle, settleVelocity;
        private float tuck;
        private Transform leftArm, rightArm;
        private Pose leftRest, rightRest;
        private float reachTime, reachDuration;
        private bool lifting;
        private Transform pickup, gripTarget, releasing;
        private Pose pickupFrom;

        private void BindHands()
        {
            if (handsRoot == null) return;
            leftArm = handsRoot.Find("Left Arm");
            rightArm = handsRoot.Find("Right Arm");
            gripTarget = rightArm.Find("Held Sample");
            if (leftArm != null) leftRest = new Pose(leftArm.localPosition, leftArm.localRotation);
            rightRest = new Pose(rightArm.localPosition, rightArm.localRotation);
            var mesh = rightArm.Find("Authored ChemistArmRight/Blender visual/ChemistArmRight_Glove");
            if (mesh != null && mesh.TryGetComponent<MeshRenderer>(out var rightRenderer))
                glove = new ChemistGrip(rightArm, rightRenderer);
            var other = leftArm == null ? null : leftArm.Find("Authored ChemistArmLeft/Blender visual/ChemistArmLeft_Glove");
            if (other != null && other.TryGetComponent<MeshRenderer>(out var leftRenderer))
                leftGlove = new ChemistGrip(leftArm, leftRenderer, true);
            handsRoot.localScale = Vector3.one * RigScale;
            handsRoot.localPosition = handsBasePosition * RigScale;
        }

        private void OnDestroy()
        {
            glove?.Dispose();
            leftGlove?.Dispose();
        }

        private void StopLocomotion()
        {
            moving = running = false;
            planarVelocity = Vector3.zero;
            bodyFollow = turnFollow = Vector2.zero;
            lag = lagVelocity = settle = settleVelocity = Vector3.zero;
            gait = sprintBlend = impact = 0f;
            sprintRequested = false;
        }

        internal void PlayReach(bool take)
        {
            FinishPickup();
            releasing = null;
            if (LabAccessibility.ReducedMotion)
            {
                ClearMotionOffsets();
                return;
            }
            if (paused || cinematic) return;
            lifting = take;
            reachTime = 0f;
            reachDuration = take ? .38f : .36f;
        }

        internal void ReleaseToTray(Transform model)
        {
            PlayReach(false);
            if (!LabAccessibility.ReducedMotion) releasing = model;
        }

        internal void PickUp(Transform model, Pose origin)
        {
            PlayReach(false);
            pickup = model;
            pickupFrom = origin;
            if (LabAccessibility.ReducedMotion || paused || cinematic) FinishPickup();
            else MovePickup(0f);
        }

        private void MovePickup(float progress)
        {
            var camera = viewCamera.transform;
            var source = pickupFrom.position - pickupFrom.rotation * ChemistGrip.BottleOffset;
            var ray = source - camera.position;
            if (Vector3.Dot(ray, camera.forward) < .05f) { FinishPickup(); return; }

            // Animate in full-size space. Compress both the displacement from
            // the eye and the bottle by the same ratio, preserving angular size.
            var t = Mathf.SmoothStep(0f, 1f, Mathf.InverseLerp(.08f, 1f, progress));
            var arc = 4f * t * (1f - t);
            var destination = (gripTarget.position - camera.position) / RigScale;
            var path = Vector3.Lerp(ray, destination, t)
                + (camera.up * .115f + camera.right * .036f) * arc;
            var size = Mathf.Lerp(1f, RigScale, t);
            var centre = camera.position + path * size;
            var rotation = Quaternion.Slerp(pickupFrom.rotation, gripTarget.rotation, t)
                * Quaternion.Euler(-7f * arc, 0f, 4f * arc);
            FollowSample(centre, Mathf.SmoothStep(0f, 1f, progress * 2.6f) * (1f - t));
            pickup.SetPositionAndRotation(centre + rotation * (ChemistGrip.BottleOffset * size), rotation);
            pickup.localScale = Vector3.one * (size / RigScale);
        }

        private void FollowSample(Vector3 centre, float weight)
        {
            var camera = viewCamera.transform;
            var ray = centre - camera.position;
            var depth = Vector3.Dot(ray, camera.forward);
            if (depth < .05f) return;
            var gripDepth = Vector3.Dot(gripTarget.position - camera.position, camera.forward);
            var point = camera.position + ray * (gripDepth / depth);
            rightArm.position += Vector3.ClampMagnitude(point - gripTarget.position, .064f) * weight;
        }

        private void FinishPickup()
        {
            // Placing mid-reach transfers ownership to the tray immediately.
            if (pickup != null && pickup.parent == gripTarget)
            {
                pickup.SetLocalPositionAndRotation(ChemistGrip.BottleOffset, Quaternion.identity);
                pickup.localScale = Vector3.one;
            }
            pickup = null;
        }

        private static float Follow(float rate, float dt) => 1f - Mathf.Exp(-rate * dt);

        // Closed-form underdamped response, stable even across long frames.
        private static void Spring(ref Vector3 value, ref Vector3 velocity, Vector3 target, float dt)
        {
            const float damping = 15f, frequency = 14f;
            var offset = value - target;
            var decay = Mathf.Exp(-damping * dt);
            var cosine = decay * Mathf.Cos(frequency * dt);
            var sine = decay * Mathf.Sin(frequency * dt) / frequency;
            value = target + offset * cosine + (velocity + damping * offset) * sine;
            velocity = velocity * (cosine - damping * sine)
                - offset * ((frequency * frequency + damping * damping) * sine);
        }

        private float InspectionTuck(float fov) => Mathf.SmoothStep(0f, 1f,
            Mathf.Max(Mathf.InverseLerp(19f, 39f, pitch), Mathf.InverseLerp(61f, 44f, fov)));

        // Input deltas already describe an angle. Only the cosmetic wrist follow
        // uses angular velocity. Look and the centre ray remain direct.
        private void StepMotion(Vector2 input, Vector2 look, bool sprint, bool careful, bool zoom, float dt)
        {
            if (paused || cinematic || dt <= 0f) return;
            var lens = viewCamera.transform;
            var targetFov = zoom ? Mathf.Min(zoomFieldOfView, 40f) : zoomFieldOfView;
            var aimScale = Mathf.Min(1f, Mathf.Tan(viewCamera.fieldOfView * Mathf.Deg2Rad * .5f)
                / Mathf.Tan(NormalFieldOfView * Mathf.Deg2Rad * .5f));
            look *= aimScale;
            transform.Rotate(Vector3.up, look.x, Space.Self);
            pitch = Mathf.Clamp(pitch - look.y, -78f, 78f);
            lens.localRotation = Quaternion.Euler(pitch, 0f, 0f);

            input = Vector2.ClampMagnitude(input, 1f);
            var speed = careful || zoom ? CarefulSpeed : sprint ? RunSpeed : WalkSpeed;
            var target = (transform.right * input.x + transform.forward * input.y) * speed;
            var braking = Vector3.Dot(planarVelocity, target - planarVelocity) < 0f;
            // Integrate the acceleration ramp only until the target is reached,
            // including short key taps and releasing the keys between frames.
            var rate = braking ? Braking : Acceleration;
            var ramp = Mathf.Min(dt, (target - planarVelocity).magnitude / rate);
            var next = Vector3.MoveTowards(planarVelocity, target, dt * rate);
            var displacement = next * dt + (planarVelocity - next) * (.5f * ramp);
            var start = transform.position;
            var airborne = !controller.isGrounded;
            if (!airborne && verticalVelocity < 0f) verticalVelocity = -2f;
            verticalVelocity += Gravity * dt;
            var collisions = controller.Move(displacement + Vector3.up * (verticalVelocity * dt));

            var travel = transform.position - start;
            travel.y = 0f;
            var distance = travel.magnitude;
            // Collisions may slide or stop us. Do not bank velocity into a wall,
            // count gravity as a step or count a depenetration as player motion.
            planarVelocity = next;
            if ((collisions & CollisionFlags.Sides) != 0 && displacement.sqrMagnitude > .00000001f)
            {
                var blocked = displacement - travel;
                if (Vector3.Dot(next, blocked) > 0f && blocked.sqrMagnitude > .00000001f)
                    planarVelocity = Vector3.ProjectOnPlane(next, blocked);
            }
            var actual = planarVelocity.magnitude;
            moving = controller.isGrounded && actual > .08f;
            running = moving && actual > WalkSpeed + .2f;
            var run = Mathf.InverseLerp(WalkSpeed, RunSpeed, actual);
            if (moving)
            {
                var stepLength = Mathf.Lerp(.57f, 1.03f, Mathf.Clamp01(actual / WalkSpeed)) + .33f * run;
                var previous = Mathf.FloorToInt(stride);
                stride += Mathf.Min(distance, displacement.magnitude) / stepLength;
                if (Mathf.FloorToInt(stride) != previous)
                {
                    impact = 1f;
                    game.AudioSystem.PlayFootstep(running, stride >= 2f, Mathf.Clamp01(actual / WalkSpeed));
                    stride %= 2f;
                }
            }

            if (LabAccessibility.ReducedMotion)
            {
                viewCamera.fieldOfView = targetFov;
                ClearMotionOffsets();
                return;
            }

            if (airborne && (collisions & CollisionFlags.Below) != 0 && verticalVelocity < -3.5f)
                settleVelocity.y -= Mathf.Min(.45f, -.06f * verticalVelocity);
            var local = transform.InverseTransformDirection(planarVelocity) / WalkSpeed;
            var direction = new Vector2(local.x, local.z);
            var inertia = bodyFollow - direction;
            bodyFollow = Vector2.Lerp(bodyFollow, direction, Follow(10f, dt));
            turnFollow = Vector2.Lerp(turnFollow, Vector2.ClampMagnitude(look / (dt * 155f), 1.5f), Follow(14f, dt));
            sprintBlend = Mathf.Lerp(sprintBlend, moving ? run : 0f, Follow(10f, dt));
            precision = Mathf.Lerp(precision, careful && !zoom ? 1f : 0f, Follow(11f, dt));
            lean = Mathf.Lerp(lean, Mathf.Clamp(-.76f * direction.x - .32f * turnFollow.x, -1.1f, 1.1f),
                Follow(10f, dt));
            // Roll about the sight line, leaving the centre ray on the mouse target.
            lens.localRotation = Quaternion.Euler(pitch, 0f, lean * aimScale);
            gait = Mathf.Lerp(gait, moving ? Mathf.Min(1f, actual / WalkSpeed) : 0f, Follow(16f, dt));
            var strength = gait * (1f + .42f * sprintBlend) * aimScale * aimScale;
            var phase = Mathf.PI * stride;
            var swing = (Mathf.Sin(phase) + .09f * Mathf.Sin(3f * phase)) * strength;
            Spring(ref settle, ref settleVelocity, new Vector3(inertia.x, -.012f * Mathf.Abs(inertia.y), inertia.y), dt);
            // Quarter-cycle offset keeps the two halves of the stride distinct.
            var bounce = -Mathf.Sin(2f * phase + .42f) * strength;
            var bob = new Vector3(.012f * swing + .008f * settle.x * aimScale, .014f * bounce - .006f * impact * strength
                + settle.y * aimScale - .165f * precision, .009f * settle.z * aimScale);
            impact *= Mathf.Exp(-23f * dt);
            if (accidentTrauma > 0f)
            {
                accidentPhase += dt * 21f;
                bob += new Vector3(Mathf.PerlinNoise(accidentPhase, 4f) - .5f,
                    Mathf.PerlinNoise(7f, accidentPhase) - .5f, 0f) * (accidentTrauma * accidentTrauma * .023f);
                accidentTrauma = Mathf.Max(0f, accidentTrauma - dt * 1.9f);
            }
            lens.localPosition = Vector3.Lerp(lens.localPosition, cameraBasePosition + bob, Follow(26f, dt));
            if (targetFov >= NormalFieldOfView) targetFov += 4f * sprintBlend;
            viewCamera.fieldOfView = Mathf.Lerp(viewCamera.fieldOfView, targetFov, Follow(14f, dt));
            tuck = Mathf.Lerp(tuck, InspectionTuck(targetFov), Follow(20f, dt));
            PoseHands(dt, swing, bounce, inertia, aimScale);
        }

        private void PoseHands(float dt, float swing, float bounce, Vector2 inertia, float aimScale)
        {
            if (handsRoot == null) return;
            breath = (breath + dt * 1.72f) % (2f * Mathf.PI);
            carry = Mathf.MoveTowards(carry, game.SelectedChemical != null ? 1f : 0f, dt * 6.5f);
            var grip = pickup != null ? Mathf.InverseLerp(.11f, .32f, reachTime) : carry;
            glove?.Set(Mathf.SmoothStep(0f, 1f, grip));
            var hold = 1f - .68f * carry;
            swing *= 1f + .44f * sprintBlend;
            var sway = new Vector3(-.024f * turnFollow.x - .017f * bodyFollow.x + .018f * inertia.x,
                .004f * Mathf.Sin(breath) + .012f * bounce - .026f * sprintBlend - .019f * turnFollow.y,
                .025f * inertia.y - .02f * sprintBlend);
            Spring(ref lag, ref lagVelocity, new Vector3(-.035f * turnFollow.x + .026f * inertia.x,
                -.031f * turnFollow.y - .014f * bounce, .038f * inertia.y - .01f * swing), dt);
            var rest = handsBasePosition + Vector3.down * (.045f + .76f * tuck);
            handsRoot.localPosition = (rest + sway * aimScale) * RigScale;
            handsRoot.localRotation = Quaternion.Euler(2f * turnFollow.y + 3f * settle.z,
                -3f * turnFollow.x, -2.3f * bodyFollow.x - 1.8f * turnFollow.x);

            var reach = 0f;
            var lift = 0f;
            var wrist = 0f;
            if (reachTime < reachDuration)
            {
                var t = reachTime / reachDuration;
                if (lifting) lift = (1f - t) * (1f - t) * Mathf.Cos(1.8f * Mathf.PI * t);
                else
                {
                    var u = Mathf.SmoothStep(0f, 1f, t);
                    reach = Mathf.Sin(Mathf.PI * u) * (1f - u * .42f);
                    wrist = -.018f * Mathf.Sin(Mathf.PI * Mathf.Clamp01(t / .22f))
                        + .012f * Mathf.Sin(Mathf.PI * Mathf.InverseLerp(.68f, 1f, t));
                }
                reachTime += dt;
            }
            var support = .17f * carry + .22f * reach;
            leftGlove?.Set(.13f + support + .035f * Mathf.Sin(breath));
            leftArm?.SetLocalPositionAndRotation(leftRest.position + new Vector3(
                .019f * swing + .065f * support, -.036f * swing + .04f * support, -.065f * swing + .09f * support),
                leftRest.rotation * Quaternion.Euler(-8f * swing, 0f, -3f * swing));
            rightArm.SetLocalPositionAndRotation(rightRest.position + CarryOffset * carry + lag * carry + new Vector3(
                -.077f * reach, .039f * swing * hold + .098f * reach - .13f * lift + wrist,
                .065f * swing * hold + .14f * reach - .044f * lift),
                rightRest.rotation * Quaternion.Euler(9f * swing * hold + 17f * reach - 12f * lift + 180f * wrist + 75f * lag.z * carry,
                    -6f * reach + 65f * lag.x * carry, 4f * swing * hold + 9f * lift - 7f * carry));
            if (pickup != null)
            {
                if (reachTime >= reachDuration) FinishPickup();
                else MovePickup(reachTime / reachDuration);
            }
            if (releasing != null)
            {
                var follow = 1f - Mathf.SmoothStep(0f, 1f, Mathf.InverseLerp(.08f, .29f, reachTime));
                if (follow <= 0f) releasing = null;
                else FollowSample(releasing.TransformPoint(-ChemistGrip.BottleOffset), follow);
            }
        }

        private static readonly Vector3 CarryOffset = new Vector3(.046f, .121f, -.035f);

        internal void ClearMotionOffsets()
        {
            FinishPickup();
            releasing = null;
            ClearAccidentTrauma();
            bodyFollow = turnFollow = Vector2.zero;
            lag = lagVelocity = settle = settleVelocity = Vector3.zero;
            gait = sprintBlend = impact = reachDuration = lean = precision = 0f;
            carry = game.SelectedChemical != null ? 1f : 0f;
            glove?.Set(carry);
            leftGlove?.Set(.13f + .17f * carry);
            tuck = InspectionTuck(viewCamera.fieldOfView);
            if (cinematic || titleView) return;
            viewCamera.transform.localPosition = cameraBasePosition;
            viewCamera.transform.localRotation = Quaternion.Euler(pitch, 0f, 0f);
            if (handsRoot == null) return;
            handsRoot.SetLocalPositionAndRotation((handsBasePosition + Vector3.down * (.045f + .76f * tuck)) * RigScale, Quaternion.identity);
            leftArm?.SetLocalPositionAndRotation(leftRest.position, leftRest.rotation);
            rightArm.SetLocalPositionAndRotation(rightRest.position + CarryOffset * carry,
                rightRest.rotation * Quaternion.Euler(0f, 0f, -7f * carry));
        }
    }
}
