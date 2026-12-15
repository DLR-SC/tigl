Modeling Movables {#movables}
=================

Movables (also called *control surfaces* or *control devices*) are the parts of a wing that can be
deflected: ailerons, flaps, slats, rudders, elevators and spoilers.
This chapter explains how movables are described in CPACS, how TiGL builds and deflects their geometry and
what you have to watch out for. It is written for beginners: no prior knowledge of the CPACS
control surface definition is assumed, but you should know how a CPACS wing with sections, segments and
a component segment looks like.

All examples are taken from the data set `movables-tutorial.cpacs.xml`, which is located in
`tests/TestData/` of the TiGL source tree and is installed to `TIGL_INSTALL_DIR/share/doc/tigl3/examples`.
It contains a swept main wing with a **slat**, a **Fowler flap**, a **spoiler** and an **aileron**, and a
vertical tail with a **rudder**:

@image html images/movables/movables_overview_neutral.png "The tutorial model in TiGLCreator, all movables at controlParameter = 0 (movables shown in green)"

@image html images/movables/movables_overview_deflected.png "The same model with all movables deflected to their maximum controlParameter"

The definitions follow the CPACS 3.5.1 schema, which is the schema version TiGL is built against
(see `cpacs_gen_input/cpacs_schema.xsd`, or the
[online CPACS documentation](https://dlr-sl.github.io/cpacs-website/pages/documentation.html)).

@tableofcontents

@section movables_concepts Basic concepts

@subsection movables_where Where movables live in CPACS

Movables are always attached to a **component segment** of a wing. Each component segment can hold three
kinds of movables:

    wing
    └── componentSegments
        └── componentSegment uID="MainWing_CS"
            └── controlSurfaces
                ├── leadingEdgeDevices     (LED: slats, Krueger flaps, droop noses)
                │   └── leadingEdgeDevice uID="Slat"
                ├── trailingEdgeDevices    (TED: flaps, ailerons, elevators, rudders)
                │   ├── trailingEdgeDevice uID="FowlerFlap"
                │   └── trailingEdgeDevice uID="Aileron"
                └── spoilers               (spoilers, airbrakes, lift dumpers)
                    └── spoiler uID="Spoiler"

A rudder or an elevator is simply a trailing edge device on the vertical or horizontal tail plane, since
in CPACS these are wings as well.

Every movable consists of the same three building blocks:

| Element       | Question it answers                                    | Required |
|---------------|--------------------------------------------------------|----------|
| `outerShape`  | *Where* on the wing is the movable and what does its cross section look like? | yes |
| `wingCutOut`  | Which part of the wing has to be removed to make room for the movable? | no (default: the hole is the movable's shape) |
| `path`        | *How* does the movable move? (hinge line and deflection steps) | yes |

Additional elements like `structure`, `tracks` and `actuators` describe the internal layout and
kinematics. They are read by TiGL but have no influence on the geometry.

@subsection movables_coordinates Positioning with eta and xsi

All positions are given in the relative coordinates of the component segment (or a wing segment):

- **eta** (\f$\eta\f$) is the relative spanwise coordinate: 0 at the inner end, 1 at the outer end of the component segment.
- **xsi** (\f$\xi\f$) is the relative chordwise coordinate: 0 at the leading edge, 1 at the trailing edge.

Every eta value comes with a `referenceUID`, which says whether it is measured on a component segment
or on a wing segment. In this chapter, all values refer to the component segment `MainWing_CS`.

@image html images/movables/movables_planform.svg "Planform of the tutorial wing in component segment coordinates"

A movable is bounded by an **inner border** and an **outer border**. Each border is a straight line
inside the wing, defined by its eta value (`etaLE`, optionally a different `etaTE` for skewed borders)
and its chordwise extent:

- a trailing edge device reaches from `xsiLE` to the wing's trailing edge,
- a leading edge device reaches from the wing's leading edge to `xsiTE` (or `xsiTEUpper`/`xsiTELower` if the upper and lower ends differ),
- a spoiler reaches from `xsiLE` to `xsiTE` and lies below the upper skin of the wing.

Between the inner and the outer border, the movable follows the wing's surface, including any kinks.

@subsection movables_controlparameter The control parameter

A movable does not have a single "deflection angle". Instead, its motion is described as a function of a
dimensionless **control parameter**. The `path/steps` element lists at least two *steps*, each of which
assigns a rotation and a translation to a value of the control parameter. For values between two steps,
TiGL interpolates linearly. Typical conventions are

- `-1 ... 0 ... 1` for ailerons, elevators and rudders (full up, neutral, full down),
- `0 ... 1` for high-lift devices and spoilers (retracted ... fully extended).

The control parameter is not stored in the CPACS file; it is a run-time state that you set in TiGLCreator or
through the API (see @ref movables_deflect). Initially, every movable is at control parameter 0, or at the
closest end of its range if 0 is outside.

@section movables_tutorial Step by step

@subsection movables_tut_aileron 1. A plain aileron

The simplest movable is a plain trailing edge device that only rotates about a hinge line.
This is the complete definition of the aileron of the tutorial model:

```xml
<trailingEdgeDevice uID="Aileron">
  <name>Aileron</name>
  <parentUID>MainWing_CS</parentUID>
  <outerShape>
    <innerBorder>
      <etaLE><eta>0.65</eta><referenceUID>MainWing_CS</referenceUID></etaLE>
      <xsiLE><xsi>0.75</xsi><referenceUID>MainWing_CS</referenceUID></xsiLE>
    </innerBorder>
    <outerBorder>
      <etaLE><eta>0.95</eta><referenceUID>MainWing_CS</referenceUID></etaLE>
      <xsiLE><xsi>0.75</xsi><referenceUID>MainWing_CS</referenceUID></xsiLE>
    </outerBorder>
  </outerShape>
  <path>
    <innerHingePoint>
      <hingeXsi>0.75</hingeXsi>
      <hingeRelHeight>0.5</hingeRelHeight>
    </innerHingePoint>
    <outerHingePoint>
      <hingeXsi>0.75</hingeXsi>
      <hingeRelHeight>0.5</hingeRelHeight>
    </outerHingePoint>
    <steps>
      <step><controlParameter>-1.0</controlParameter><hingeLineRotation>-20</hingeLineRotation></step>
      <step><controlParameter>0.0</controlParameter><hingeLineRotation>0</hingeLineRotation></step>
      <step><controlParameter>1.0</controlParameter><hingeLineRotation>20</hingeLineRotation></step>
    </steps>
  </path>
</trailingEdgeDevice>
```

Reading it from top to bottom:

- `parentUID` is the component segment the aileron belongs to.
- `outerShape`: the aileron spans from \f$\eta = 0.65\f$ to \f$\eta = 0.95\f$ and covers the rear 25 % of the chord
  (\f$\xi = 0.75 \dots 1\f$). Since no shape information is given, the border is a straight cut perpendicular to the
  wing's chord plane.
- `path`: the two **hinge points** define the hinge line. Each is given by its chordwise position `hingeXsi` and its
  relative height between the lower (0) and the upper (1) skin, `hingeRelHeight`. Here, the hinge line runs along the
  aileron's leading edge in the middle of the airfoil.
- `steps`: at control parameter -1 the aileron is rotated by -20° about the hinge line, at +1 by +20°.
  A **positive `hingeLineRotation` moves the trailing edge down** on a starboard wing (right-hand rule about
  the hinge line, pointing from the inner to the outer hinge point).

@image html images/movables/movables_aileron.png "Aileron seen from behind at the wing tip, controlParameter = -1, 0 and +1"

@note The wing of the tutorial model has `symmetry="x-z-plane"`. TiGL mirrors the deflected movable
together with the wing, so the port aileron deflects in the *same* direction as the starboard aileron. Deflecting
ailerons antisymmetrically requires two separately modeled wings (but see the known issue on port-side wings
in @ref movables_deviations).

@subsection movables_tut_flap 2. A Fowler flap

A Fowler flap moves backwards and downwards while it rotates. It also needs a rounded nose and a properly
sized hole in the wing. The tutorial flap uses three additional features:

**A shaped leading edge.** `leadingEdgeShape` gives the movable a rounded nose instead of a straight cut:

```xml
<innerBorder>
  <etaLE><eta>0.08</eta><referenceUID>MainWing_CS</referenceUID></etaLE>
  <xsiLE><xsi>0.7</xsi><referenceUID>MainWing_CS</referenceUID></xsiLE>
  <leadingEdgeShape>
    <relHeightLE>0.5</relHeightLE>
    <xsiUpperSkin>0.75</xsiUpperSkin>
    <xsiLowerSkin>0.75</xsiLowerSkin>
  </leadingEdgeShape>
</innerBorder>
```

The nose point of the flap is at `xsiLE` and at `relHeightLE` between the lower and upper skin. From there, the
flap contour runs back to the points on the upper and lower skin from which the flap follows the wing's skin.
These points are given by `xsiUpperSkin` and `xsiLowerSkin`, which are measured **along the flap's chord, from the
flap's trailing edge (0) to the flap's leading edge (1)**, see figure a) below.

**A wing cut-out.** Without a `wingCutOut`, the hole in the wing has exactly the flap's shape. To leave a gap
between flap and wing, the cut-out of the upper and lower skin can be set separately:

```xml
<wingCutOut>
  <upperSkin><xsiInnerBorder>0.9</xsiInnerBorder><xsiOuterBorder>0.9</xsiOuterBorder></upperSkin>
  <lowerSkin><xsiInnerBorder>0.9</xsiInnerBorder><xsiOuterBorder>0.9</xsiOuterBorder></lowerSkin>
</wingCutOut>
```

@attention TiGL measures these xsi values in the same flap-local coordinate as `xsiUpperSkin`
(0 = flap trailing edge, 1 = flap leading edge), *not* on the wing chord as written in the CPACS documentation.
For the flap above (\f$\xi_{LE} = 0.7\f$), a value of 0.9 places the skin cut at
\f$\xi = 1 - 0.9 \cdot (1 - 0.7) = 0.73\f$ of the wing chord. See @ref movables_deviations.

**A multi-step path with translations.** Each step can translate the inner and the outer hinge point in
addition to the rotation:

```xml
<steps>
  <step>
    <controlParameter>0.0</controlParameter>
    <innerHingeTranslation><x>0</x><y>0</y><z>0</z></innerHingeTranslation>
    <outerHingeTranslation><x>0</x><z>0</z></outerHingeTranslation>
    <hingeLineRotation>0</hingeLineRotation>
  </step>
  <step>
    <controlParameter>0.5</controlParameter>
    <innerHingeTranslation><x>0.35</x><y>0</y><z>-0.05</z></innerHingeTranslation>
    <outerHingeTranslation><x>0.35</x><z>-0.05</z></outerHingeTranslation>
    <hingeLineRotation>10</hingeLineRotation>
  </step>
  <step>
    <controlParameter>1.0</controlParameter>
    <innerHingeTranslation><x>0.6</x><y>0</y><z>-0.15</z></innerHingeTranslation>
    <outerHingeTranslation><x>0.6</x><z>-0.15</z></outerHingeTranslation>
    <hingeLineRotation>30</hingeLineRotation>
  </step>
</steps>
```

Translations are given in metres. Only the inner hinge point has a `y` component; the outer hinge point always moves
by the same amount in `y`. The intermediate step at 0.5 lets the flap first move mostly backwards and then rotate
down: TiGL interpolates linearly between neighbouring steps, so with enough steps any track can be approximated.

@attention Always specify `outerHingeTranslation` explicitly. CPACS says it defaults to the inner translation,
but TiGL uses \f$x = z = 0\f$ in this case, which twists the flap instead of moving it.

@image html images/movables/movables_sections.svg "Cross sections: a) shape parameters of a trailing edge device, b) of a leading edge device, c) a deflection step (as computed by TiGL)"

@image html images/movables/movables_fowler_flap.png "The Fowler flap at controlParameter = 0, 0.5 and 1 (view from behind and below)"

@subsection movables_tut_slat 3. A slat

Leading edge devices are defined like trailing edge devices, with the roles of leading and trailing edge swapped.
A border has an `etaLE` and the chordwise end of the slat, either as `xsiTE` (with a `referenceUID`) or as the
pair `xsiTEUpper`/`xsiTELower`. The `innerShape` describes the concave rear side of the slat:

```xml
<innerBorder>
  <etaLE><eta>0.25</eta><referenceUID>MainWing_CS</referenceUID></etaLE>
  <xsiTEUpper>0.15</xsiTEUpper>
  <xsiTELower>0.15</xsiTELower>
  <innerShape>
    <relHeightTE>0.5</relHeightTE>
    <xsiTE>0.075</xsiTE>
  </innerShape>
</innerBorder>
```

All xsi values of a leading edge device border, including `innerShape/xsiTE`, are measured on the wing chord:
the slat above ends at 15 % of the wing chord on both skins. `innerShape/xsiTE` and `relHeightTE` position the
most forward point of the concave rear side, here at 7.5 % of the wing chord and half the local thickness, see
figure b) above. `innerShape/xsiTE` must therefore lie between 0 and `xsiTE` of the border.

@note TiGL 3.5.0 and older interpreted `innerShape/xsiTE` (and `cutOutProfileControlPoint/xsi` of a leading
edge device's `wingCutOut`) relative to the slat, from its trailing edge (0) to the wing's leading edge (1), and
placed the slat's trailing edge too far forward. Files written for the old interpretation have to be converted:
the new value is \f$(1 - \text{old value}) \cdot\f$ `xsiTE` of the border, e.g. 0.5 becomes 0.075 in the
example above ([issue 1490](https://github.com/DLR-SC/tigl/issues/1490)).

**A slat with a straight, blunt trailing edge.** The shape element is optional. Without `innerShape`,
`leadingEdgeShape` or `airfoil`, the slat is cut off by a straight line from `xsiTEUpper` on the upper skin to
`xsiTELower` on the lower skin. If the two values differ, the trailing edge is slanted:

```xml
<innerBorder>
  <etaLE><eta>0.25</eta><referenceUID>MainWing_CS</referenceUID></etaLE>
  <xsiTEUpper>0.15</xsiTEUpper>
  <xsiTELower>0.10</xsiTELower>
</innerBorder>
```

With the same definition for the outer border, the slat of the tutorial model looks like this in a cut through the
wing (computed by TiGL):

@image html images/movables/movables_slat_flat_te.svg "Cut through the wing at eta = 0.55: a) the tutorial slat with innerShape, b) the same slat without shape element, xsiTEUpper = 0.15 and xsiTELower = 0.10"

With `xsiTEUpper` > `xsiTELower`, as above, the slat covers more of the upper skin than of the lower skin, and the
wing's lower skin begins further forward than its upper skin. For a cut perpendicular to the chord, give a single
`xsiTE` (or the same value for `xsiTEUpper` and `xsiTELower`).

@note TiGL currently logs an "Invalid choice configuration" error when reading such a border, although the
definition is valid CPACS. The message can be ignored; the slat is built correctly.

The slat's path moves the hinge forwards and down and rotates the slat nose down with a **negative**
`hingeLineRotation`:

```xml
<step>
  <controlParameter>1.0</controlParameter>
  <innerHingeTranslation><x>-0.25</x><y>0</y><z>-0.12</z></innerHingeTranslation>
  <outerHingeTranslation><x>-0.25</x><z>-0.12</z></outerHingeTranslation>
  <hingeLineRotation>-20</hingeLineRotation>
</step>
```

@image html images/movables/movables_slat.png "The slat at controlParameter = 0 and 1 (view from the front and below)"

@subsection movables_tut_spoiler 4. A spoiler

Spoilers are panels on the upper side of the wing, in front of the flaps. Deployed, they rotate upwards about a
hinge line near their leading edge. On both wings together, they reduce lift and increase drag (lift dumpers,
airbrakes); on one wing only, they help the ailerons to roll the aircraft. This is the complete definition of the
spoiler of the tutorial model:

```xml
<spoilers>
  <spoiler uID="Spoiler">
    <name>Spoiler</name>
    <parentUID>MainWing_CS</parentUID>
    <outerShape>
      <innerBorder>
        <etaLE><eta>0.3</eta><referenceUID>MainWing_CS</referenceUID></etaLE>
        <xsiLE><xsi>0.6</xsi><referenceUID>MainWing_CS</referenceUID></xsiLE>
        <xsiTE><xsi>0.75</xsi><referenceUID>MainWing_CS</referenceUID></xsiTE>
        <relHeightLE>0.7</relHeightLE>
      </innerBorder>
      <outerBorder>
        <etaLE><eta>0.55</eta><referenceUID>MainWing_CS</referenceUID></etaLE>
        <xsiLE><xsi>0.6</xsi><referenceUID>MainWing_CS</referenceUID></xsiLE>
        <xsiTE><xsi>0.75</xsi><referenceUID>MainWing_CS</referenceUID></xsiTE>
        <relHeightLE>0.7</relHeightLE>
      </outerBorder>
    </outerShape>
    <path>
      <innerHingePoint>
        <hingeXsi>0.6</hingeXsi>
        <hingeRelHeight>1.0</hingeRelHeight>
      </innerHingePoint>
      <outerHingePoint>
        <hingeXsi>0.6</hingeXsi>
        <hingeRelHeight>1.0</hingeRelHeight>
      </outerHingePoint>
      <steps>
        <step><controlParameter>0.0</controlParameter><hingeLineRotation>0</hingeLineRotation></step>
        <step><controlParameter>1.0</controlParameter><hingeLineRotation>-45</hingeLineRotation></step>
      </steps>
    </path>
  </spoiler>
</spoilers>
```

The `spoilers` element is a sibling of `trailingEdgeDevices` and `leadingEdgeDevices` in `controlSurfaces`.
Reading the definition from top to bottom:

- `outerShape`: unlike flaps and slats, a spoiler has both a chordwise start `xsiLE` and end `xsiTE`, measured on
  the wing chord. The spoiler is a **wedge below the upper skin**:
  - its upper side is the wing's upper skin from `xsiLE` to `xsiTE`,
  - its front face drops from the upper skin at `xsiLE` down to `relHeightLE`, the relative height between the lower
    (0) and the upper (1) skin,
  - its lower side runs straight from there to the upper skin at `xsiTE`.

  `relHeightLE` is optional. CPACS defines no default; TiGL uses 0.5.
- `xsiTE` usually reaches over the nose of the flap behind the spoiler, as in the figure below (0.75, while the flap
  starts at 0.7). TiGL does not trim either of the two, so the flap needs a `leadingEdgeShape` whose nose stays below
  the spoiler. The tutorial flap has one.
- `path`: the hinge line runs along the spoiler's leading edge on the upper skin (`hingeXsi` = `xsiLE`,
  `hingeRelHeight` = 1). At control parameter 1 the spoiler is rotated by -45°: a **negative `hingeLineRotation`
  raises the spoiler** on a starboard wing, see @ref movables_tut_aileron.

@image html images/movables/movables_spoiler_section.svg "Cut through the wing at eta = 0.42: the spoiler at controlParameter = 0 and 1 and the nose of the Fowler flap behind it (computed by TiGL)"

@image html images/movables/movables_spoiler.png "The spoiler at controlParameter = 0 and 1 (view from behind and above)"

**Placing the hinge.** When the spoiler is raised, its front face rotates about the hinge line. With the hinge at
the upper end of the front face, as above, the face swings backwards, out of the wing. With the hinge further down,
e.g. at `hingeRelHeight` = `relHeightLE`, the part of the front face above the hinge swings forward into the fixed
wing.

Things that work differently from flaps and slats:

- CPACS does not allow hinge translations for spoilers. TiGL applies `innerHingeTranslation` and
  `outerHingeTranslation` anyway, but logs a warning if they are not zero.
- TiGL ignores a `wingCutOut` of a spoiler and logs a warning. The hole in the wing always has exactly the shape of
  the spoiler.
- `leadingEdgeShape` is not supported for spoiler borders (TiGL logs an error and builds the default wedge).
  `airfoil` is supported if both borders reference an airfoil.

@note Without `relHeightLE`, TiGL currently logs an "Invalid choice configuration" error for each spoiler border,
although the definition is valid CPACS. The message can be ignored; the spoiler is built with the default value.

@note As for the aileron, TiGL mirrors the deflected spoiler together with the wing. Both spoilers deploy together,
which is right for airbrakes and lift dumpers. Roll spoilers on one side only need separately modeled wings.

@subsection movables_tut_rudder 5. A rudder

The vertical tail of the tutorial model is a wing rotated by 90° about the x-axis. Its rudder is a plain
trailing edge device like the aileron, with \f$\pm 25°\f$ at control parameter \f$\pm 1\f$:

@image html images/movables/movables_rudder.png "The rudder seen from behind at controlParameter = -1, 0 and +1"

@warning For hinge lines that are (almost) parallel to the global x-z plane, such as rudders of vertical tails, the
direction of rotation in TiGL depends on the sign of a tiny y-component of the hinge line. In the
tutorial model, rotating the vertical tail by 90.001° instead of 90° flips the rudder deflection. Always check the
direction of rudder deflections visually (see GitHub issues [906](https://github.com/DLR-SC/tigl/issues/906) and [947](https://github.com/DLR-SC/tigl/issues/947)).

@section movables_deflect Deflecting movables

@subsection movables_deflect_gui In TiGLCreator

Open the file and choose **Draw → Wings → Wing Flaps** and select a wing. TiGLCreator draws the wing with
cut-outs and the movables in green, and opens a dialog with one slider per movable. The dialog also shows the
interpolated `hingeLineRotation` of the current control parameter:

@image html images/movables/movables_creator_dialog.png "TiGLCreator dialog for setting the control parameters"

In the @ref gui_console "TiGLCreator console", the same can be scripted:

    tigl.controlSurfaceSetControlParameter("FowlerFlap", 0.5)
    app.getDocument().drawWingFlaps("MainWing")
    app.viewer.makeScreenshot("flap.png", true, 1600, 900, 95)

@subsection movables_deflect_api With the TiGL API

The C API (and all bindings built upon it) provides functions to query and set the control parameter of a
movable by its UID. In Python:

```py
from tigl3.tigl3wrapper import Tigl3
from tixi3.tixi3wrapper import Tixi3

tixi = Tixi3()
tixi.open("movables-tutorial.cpacs.xml")
tigl = Tigl3()
tigl.open(tixi, "")

print(tigl.getControlSurfaceCount("MainWing_CS"))              # 4: two TEDs, one LED and one spoiler
print(tigl.getTrailingEdgeDeviceUID("MainWing_CS", 1))         # FowlerFlap
print(tigl.getLeadingEdgeDeviceUID("MainWing_CS", 1))          # Slat
print(tigl.getSpoilerUID("MainWing_CS", 1))                    # Spoiler
print(tigl.controlSurfaceGetMinimumControlParameter("Aileron"))  # -1.0
print(tigl.controlSurfaceGetMaximumControlParameter("Aileron"))  #  1.0

tigl.controlSurfaceSetControlParameter("FowlerFlap", 0.5)
tigl.controlSurfaceSetControlParameter("Rudder", 5.0)          # clamped to 1.0

tigl.exportConfiguration("deflected.stp", False, 0.01)
```

In C, the corresponding functions are ::tiglGetControlSurfaceCount,
::tiglGetTrailingEdgeDeviceUID, ::tiglGetLeadingEdgeDeviceUID, ::tiglGetSpoilerUID, ::tiglGetControlSurfaceType,
::tiglControlSurfaceGetMinimumControlParameter, ::tiglControlSurfaceGetMaximumControlParameter,
::tiglControlSurfaceGetControlParameter and ::tiglControlSurfaceSetControlParameter.

Things to know when using the API:

- ::tiglGetControlSurfaceCount returns the number of trailing edge devices, leading edge devices and spoilers
  together, but there are no functions to get the number of each kind. Use TiXI to count the
  `trailingEdgeDevice`, `leadingEdgeDevice` and `spoiler` elements, as done in `example_movables.py`.
  ::tiglGetControlSurfaceType tells the kind of a movable (`TRAILING_EDGE_DEVICE`, `LEADING_EDGE_DEVICE` or
  `SPOILER`).
- ::tiglGetTrailingEdgeDeviceUID, ::tiglGetLeadingEdgeDeviceUID and ::tiglGetSpoilerUID return `TIGL_INDEX_ERROR`
  if the component segment has no movables of the requested kind.
- ::tiglGetControlSurfaceUID is deprecated. Its index runs over the trailing edge devices, then the leading edge
  devices, then the spoilers.
- Control parameters outside of the range of the steps are clamped to the range.
- **Exports and lofts:** a wing is built with its cut-outs and (deflected) movables only after the control
  parameter of one of its movables was *changed*. Without that, exports contain the clean wing without movables.
  Setting a control parameter to its current value does not count as a change. To export the movables in their
  neutral position, set a control parameter to a different value and then back to 0.

The following script, shipped as `example_movables.py` in the examples directory, lists all movables of a file
together with their control parameter ranges, deflects them and exports the result:

@include example_movables.py

@section movables_api_positioning Positioning a movable from global coordinates

Often the position of a movable is known in global coordinates, e.g. the hinge line from a CAD model or a
kinematics analysis. CPACS, however, expects relative coordinates of the component segment. This section shows
how to convert global points into a CPACS movable definition with the Python API, and how to check the result with
the hinge line getters.

@subsection movables_api_hinge The hinge line getters

The internal Python API (module `tigl3.configuration`, see @ref lib_intrernal_python_demo) gives access to the
hinge line that TiGL computes from `path/innerHingePoint` and `path/outerHingePoint`. Both
`CCPACSTrailingEdgeDevice`, `CCPACSLeadingEdgeDevice` and `CCPACSSpoiler` provide `get_inner_hinge_point()` and
`get_outer_hinge_point()` (`GetInnerHingePoint()` and `GetOuterHingePoint()` in C++):

```py
from tigl3.configuration import CCPACSConfigurationManager

# tigl is an opened Tigl3 object, as in the examples above
config = CCPACSConfigurationManager.get_instance().get_configuration(tigl._handle.value)
control_surfaces = config.get_wing("MainWing").get_component_segment("MainWing_CS").get_control_surfaces()
flap = control_surfaces.get_trailing_edge_devices().get_trailing_edge_device("FowlerFlap")

inner = flap.get_inner_hinge_point()
outer = flap.get_outer_hinge_point()
print("inner hinge point: (%.3f, %.3f, %.3f)" % (inner.X(), inner.Y(), inner.Z()))  # (3.004, 0.723, 0.050)
print("outer hinge point: (%.3f, %.3f, %.3f)" % (outer.X(), outer.Y(), outer.Z()))  # (4.328, 5.425, 0.379)

# the hinge line of the deflected flap
tigl.controlSurfaceSetControlParameter("FowlerFlap", 1.0)
p = inner.Transformed(flap.get_flap_transform())
print("deflected inner hinge point: (%.3f, %.3f, %.3f)" % (p.X(), p.Y(), p.Z()))  # (3.604, 0.723, -0.100)
```

The points are given in global coordinates and refer to the *undeflected* movable, i.e. they do not depend on the
control parameter. To get the hinge line of the deflected movable, apply `get_flap_transform()`, as shown above:
at control parameter 1, the hinge of the Fowler flap is moved by the step translation (0.6, 0, -0.15). For wings
with `symmetry`, the points refer to the original, not to the mirrored side.

@subsection movables_api_position_steps From global points to CPACS

Given the two hinge points in global coordinates, the movable is positioned in three steps:

1. **eta and xsi.** ::tiglWingComponentSegmentPointGetEtaXsi (`wingComponentSegmentPointGetEtaXsi` in Python)
   projects a point onto the chord face of the component segment and returns its eta and xsi coordinates, together
   with the distance of the point from the chord face.
2. **Borders and hinge positions.** The hinge points of a movable lie on its inner and outer border: TiGL evaluates
   them at the `etaLE` of the respective border. So the eta value of a hinge point is the `etaLE` of its border, and
   its xsi value is `hingeXsi`. In the example below, the leading edge of the aileron is placed on the hinge line as
   well (`xsiLE = hingeXsi`).
3. **Height.** `hingeRelHeight` is relative to the local thickness of the wing, measured along the normal of the
   component segment's mid plane. The easiest way to get it is to ask TiGL: with `hingeRelHeight` = 0 and 1, the
   hinge point getters return the points on the lower and the upper skin. The relative position of the given point
   between these two is the `hingeRelHeight`.

The following script, shipped as `example_movables_positioning.py`, moves the aileron of the tutorial model such
that its hinge line runs through two given points. It modifies the CPACS document with TiXI, re-reads the
configuration after each change and finally checks that TiGL's hinge points coincide with the given points:

@include example_movables_positioning.py

Its output:

    inner hinge point before: (4.5770, 5.8767, 0.4108)
    outer hinge point before: (5.3049, 8.5890, 0.6005)
    inner point: eta = 0.6303, xsi = 0.7181 (distance from chord face: 0.019 m)
    outer point: eta = 0.9301, xsi = 0.7802 (distance from chord face: 0.008 m)
    inner point: hingeRelHeight = 0.3924
    outer point: hingeRelHeight = 0.4189
    inner hinge point: (4.4500, 5.7000, 0.3800), deviation from the given point: 1.65e-06 m
    outer hinge point: (5.3100, 8.4100, 0.5800), deviation from the given point: 4.46e-06 m
    Saved movables_positioned.cpacs.xml and movables_positioned.stp

Things to keep in mind:

- The given points have to be on the side of the wing that is defined in CPACS (here: starboard, \f$y > 0\f$),
  not on the mirrored side.
- A point that is not located on the line between lower and upper skin found in step 3 (e.g. because it is outside
  of the wing) cannot be reached exactly. The deviation printed at the end shows how well it was matched. Hinge
  points outside of the wing need the `translation` element of the hinge point in addition.
- Skewed borders (`etaTE` different from `etaLE`) are not covered by the example, since TiGL evaluates the hinge
  points at `etaLE` only.

@section movables_tips Checklist for your own movables

- Steps must be sorted by increasing `controlParameter`, and there must be at least two. Add a neutral step
  (all zero) at the control parameter where the movable is retracted.
- Give `outerHingeTranslation` explicitly whenever you use `innerHingeTranslation`.
- `hingeXsi` and `hingeRelHeight` must be between 0 and 1. To place a hinge point outside of the wing (e.g. a dropped
  hinge), use the optional `translation` element of the hinge point, which is a translation in metres in wing
  coordinates (GitHub issue [1267](https://github.com/DLR-SC/tigl/issues/1267)).
- Borders should not lie exactly on the plane of a wing section; TiGL then fails to compute the border shape
  (GitHub issue [871](https://github.com/DLR-SC/tigl/issues/871)). Shift the eta value slightly.
- Use eta `referenceUID`s that point to the component segment or to one of its wing segments. Referencing another
  movable (for multi-slotted flaps) is not supported (GitHub issue [1242](https://github.com/DLR-SC/tigl/issues/1242)).
- Use a modest number of movables per wing when exporting: every movable adds a boolean cut to the wing.

@section movables_support Support of the CPACS movables definition in TiGL

@subsection movables_supported Supported, partially supported and unsupported features

| CPACS element | Status in TiGL |
|---|---|
| `trailingEdgeDevices`, `leadingEdgeDevices`, `spoilers` | supported |
| `parentUID` pointing to another TED (multi-slotted flaps) | **not supported** ([issue 1242](https://github.com/DLR-SC/tigl/issues/1242)) |
| border `etaLE`, `etaTE`, `xsiLE` / `xsiTE` | supported |
| border `xsiTEUpper` / `xsiTELower` (LED) | supported |
| TED border `leadingEdgeShape` | supported |
| TED border `innerShape` | **not supported** (error) |
| TED border without any shape element | supported: straight cut at `xsiLE` |
| LED border `innerShape` | supported |
| LED border `leadingEdgeShape` | **not supported** (error) |
| LED border without any shape element | supported: straight, blunt trailing edge from `xsiTEUpper` to `xsiTELower` ([issue 1490](https://github.com/DLR-SC/tigl/issues/1490)) |
| spoiler border `relHeightLE` | supported; defaults to 0.5 if missing (CPACS defines no default) |
| spoiler border `leadingEdgeShape` | **not supported** (error, built as if `relHeightLE` were missing) |
| border `airfoil` | partially: only `scalZ` is used, `rotX` and `scalY` are ignored. Spoilers: only if both borders reference an airfoil (otherwise error, both built as wedges) |
| `outerShape/intermediateAirfoils` | **ignored**: movables are lofted between their inner and outer border only |
| `wingCutOut` of a spoiler | **ignored** (warning): the spoiler itself is cut out of the wing |
| `wingCutOut/upperSkin`, `lowerSkin` with `xsiInnerBorder` / `xsiOuterBorder` | supported for TEDs (deviating interpretation), **ignored for LEDs** |
| `wingCutOut/upperSkin`, `lowerSkin` with `sparUID` | **not supported** (error) |
| `wingCutOut/cutOutProfileControlPoint` | supported; deviating interpretation for TEDs (see below) |
| `wingCutOut/cutOutProfiles` | **ignored** |
| `wingCutOut/innerBorder`, `outerBorder` with `etaLE`/`etaTE` | supported |
| `wingCutOut/innerBorder`, `outerBorder` with `ribDefinitionUID`/`ribNumber` | **not supported** (error) |
| `path/innerHingePoint`, `outerHingePoint` incl. `translation` | supported; `hingeXsi` and `hingeRelHeight` restricted to [0, 1] ([issue 1267](https://github.com/DLR-SC/tigl/issues/1267)) |
| `path/steps` | supported, with deviations (see below). Hinge translations of spoilers, which CPACS does not allow, are applied with a warning |
| overlap of a spoiler with the movable behind it | not checked; neither shape is trimmed |
| `structure`, `tracks` | read, no geometry |
| `actuators`, `cruiseRollers`, `interconnectionStruts`, `zCouplings` | ignored |

@subsection movables_deviations Deviations from the CPACS definition

| Topic | CPACS 3.5.1 | TiGL |
|---|---|---|
| Frame of `innerHingeTranslation` / `outerHingeTranslation` | hinge line coordinate system: x = wing x-axis, y = hinge line (inner → outer), z by right-hand rule | global x, y, z axes. Equal for x/z translations on a horizontal, untransformed wing; different for y translations on swept hinge lines and for rotated wings (e.g. vertical tails) |
| Default of `outerHingeTranslation` | values of the inner hinge translation | x = z = 0 (y is always taken from the inner translation) |
| Sense of `hingeLineRotation` | right-hand rule about the hinge line from the inner to the outer hinge point | right-hand rule about the hinge line oriented towards global +y. Identical for starboard wings, opposite for explicitly modeled port wings ([issue 906](https://github.com/DLR-SC/tigl/issues/906)), undefined for hinge lines without y-component, e.g. rudders ([issue 947](https://github.com/DLR-SC/tigl/issues/947)) |
| TED `wingCutOut`: skin `xsi...Border` and `cutOutProfileControlPoint/xsi` | relative to the parent (wing) chord | relative to the TED's chord, from the TED's trailing edge (0) to its leading edge (1) |
| Hinge point eta for skewed borders (`etaTE` ≠ `etaLE`) | at the border | taken at `etaLE` |
