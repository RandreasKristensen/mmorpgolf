# Cart look-back arm animation

When backing up and looking behind, twist the seated upper body and rest the
arm on that side along the top of the seat back. Support looking over either
shoulder and scrolling the view continuously through a full 360 degrees.

- [ ] Add right- and left-shoulder look-back poses with a believable seated
  torso twist and the corresponding hand planted on the seat back.
- [ ] Change shoulders with a release -> turn -> plant transition: lift the
  planted hand, bend its elbow clear, unwind the torso, then reach and plant
  the opposite arm. Do not interpolate planted hands through the seat or body.
- [ ] Keep the head following the view while the shoulders change sides;
  keep the pelvis seated and limit the torso to a believable twist.
- [ ] Near directly behind, retain the shoulder approached from until the
  view moves farther across the boundary. Tiny look movements must not make
  the arms repeatedly swap. Handle angle wrapping without a pose snap.
- [ ] Return the arm smoothly to its normal driving pose when looking forward.
- [ ] Verify clockwise and counterclockwise full rotations, reversing the look
  during a handover, slow movement around directly behind, and fast view turns.
  Add projected pose checks for correct arm side, orientation and seat contact;
  inspect the movement in game for clipping and hand sliding.

Read [rendering rules](../rendering_rules.md) before implementation. This is
presentation work; reuse the existing seated pose and animation paths.
Remove this plan when implemented.
