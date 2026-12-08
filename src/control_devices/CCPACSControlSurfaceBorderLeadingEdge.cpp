/*
 * Copyright (C) 2025 German Aerospace Center (DLR/SC)
 *
 * Created: 2025 Ole Albers <ole.albers@dlr.de>
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "CCPACSControlSurfaceBorderLeadingEdge.h"
#include "CCPACSControlSurfaceOuterShapeLeadingEdge.h"
#include "CCPACSLeadingEdgeDevice.h"
#include "CControlSurfaceBorderBuilder.h"
#include "ControlSurfaceDeviceHelper.h"
#include "tigletaxsifunctions.h"
#include "CTiglError.h"

#include "CNamedShape.h"
#include "Debugging.h"
#include <cassert>

namespace tigl
{

namespace
{
    // The border spans from the leading edge of the wing to the trailing edge of the device,
    // so it has no extent if the trailing edge of the device is at the leading edge of the wing.
    void CheckXsiTE(double xsiTE)
    {
        if (xsiTE < 1e-10) {
            throw CTiglError("The trailing edge of a leading edge device border must be behind the leading edge of "
                             "the wing (xsiTE > 0).");
        }
    }
} // namespace

CCPACSControlSurfaceBorderLeadingEdge::CCPACSControlSurfaceBorderLeadingEdge(
    CCPACSControlSurfaceOuterShapeLeadingEdge* parent, CTiglUIDManager* uidMgr)
    : generated::CPACSControlSurfaceBorderLeadingEdge(parent, uidMgr)
{
}

TopoDS_Wire CCPACSControlSurfaceBorderLeadingEdge::GetWire(PNamedShape wingShape, gp_Vec upDir) const
{
    assert(wingShape);

    // Compute cutout plane
    CTiglControlSurfaceBorderCoordinateSystem coords = GetCoordinateSystem(upDir);
    CControlSurfaceBorderBuilder builder(coords, wingShape->Shape());

    TopoDS_Wire wire;
    if (getXsiTE() > 1 - 1e-3) {

        wire = builder.wholeWingBorder();
    }

    else if (GetLeadingEdgeShape_choice2().is_initialized()) {
        throw CTiglError("Leading edge device with LeadingEdgeShape not implemented");
    }

    else if (GetInnerShape_choice1().is_initialized()) {

        // all xsi values, including innerShape's xsiTE, are relative to the chord of the parent
        wire = builder.borderWithInnerShape(GetInnerShape_choice1()->GetRelHeightTE(),
                                            toBorderXsi(GetInnerShape_choice1()->GetXsiTE()),
                                            toBorderXsi(getXsiTEUpper()), toBorderXsi(getXsiTELower()));
    }

    else if (GetAirfoil_choice3().is_initialized()) {

        wire = GetAirfoilWire(coords);
    }

    else {
        // No shape definition given (it is optional in CPACS): straight, blunt trailing edge.
        wire = builder.borderSimpleLeadingEdgeDevice(toBorderXsi(getXsiTEUpper()), toBorderXsi(getXsiTELower()));
    }

#ifdef DEBUG
    DEBUG_SCOPE(debug);
    debug.dumpShape(wire, "controldevice-border-wire");
#endif

    return wire;
}

TopoDS_Wire
CCPACSControlSurfaceBorderLeadingEdge::GetAirfoilWire(CTiglControlSurfaceBorderCoordinateSystem& coords) const
{
    assert(GetAirfoil_choice3().is_initialized());

    CCPACSWingProfile& profile = uidMgr().ResolveObject<CCPACSWingProfile>(GetAirfoil_choice3()->GetAirfoilUID());
    TopoDS_Wire w              = profile.GetWire();

    const CTiglTransformation total =
        ControlSurfaceDeviceHelper::GetBorderAirfoilTransformation(coords, GetAirfoil_choice3()->GetScalZ());

    w = TopoDS::Wire(total.Transform(w));
    return w;
}

CTiglControlSurfaceBorderCoordinateSystem CCPACSControlSurfaceBorderLeadingEdge::GetCoordinateSystem(gp_Vec upDir) const
{
    const auto& segment = ComponentSegment(*this);
    auto& etaLE         = GetEtaLE();
    auto& etaTE         = GetEtaTE().is_initialized() ? GetEtaTE().value() : GetEtaLE();
    gp_Pnt pLE          = segment.GetPoint(transformEtaToCSOrTed(etaLE, *m_uidMgr), getXsiLE());
    const double xsiTE  = getXsiTE();
    CheckXsiTE(xsiTE);
    gp_Pnt pTE          = segment.GetPoint(transformEtaToCSOrTed(etaTE, *m_uidMgr), xsiTE);

    CTiglControlSurfaceBorderCoordinateSystem coords(pLE, pTE, upDir);
    return coords;
}

CCPACSControlSurfaceBorderLeadingEdge::ShapeType CCPACSControlSurfaceBorderLeadingEdge::GetShapeType() const
{
    if (GetAirfoil_choice3().is_initialized()) {
        return ShapeType::AIRFOIL;
    }
    else if (GetLeadingEdgeShape_choice2().is_initialized()) {
        return ShapeType::LE_SHAPE;
    }
    else {
        return ShapeType::SIMPLE;
    }
}

double CCPACSControlSurfaceBorderLeadingEdge::getEtaTE() const
{
    if (GetEtaTE().is_initialized()) {
        return GetEtaTE()->GetEta();
    }
    else {
        return getEtaLE();
    }
}

double CCPACSControlSurfaceBorderLeadingEdge::getEtaLE() const
{
    return GetEtaLE().GetEta();
}

double CCPACSControlSurfaceBorderLeadingEdge::getXsiLE() const
{
    return 0.0;
}

double CCPACSControlSurfaceBorderLeadingEdge::getXsiTE() const
{
    return std::max(getXsiTEUpper(), getXsiTELower());
}

double CCPACSControlSurfaceBorderLeadingEdge::getXsiTEUpper() const
{
    if (GetXsiTE_choice1().is_initialized()) {
        return GetXsiTE_choice1()->GetXsi();
    }
    if (!GetXsiTEUpper_choice2().is_initialized()) {
        throw CTiglError("LED relative chordwise trailing edge xsiTE and/ or xsiTEUpper not specified in CPACS file.");
    }
    return GetXsiTEUpper_choice2().value();
}

double CCPACSControlSurfaceBorderLeadingEdge::getXsiTELower() const
{
    if (GetXsiTE_choice1().is_initialized()) {
        return GetXsiTE_choice1()->GetXsi();
    }
    if (!GetXsiTELower_choice2().is_initialized()) {
        throw CTiglError("LED relative chordwise trailing edge xsiTE and/ or xsiTELower not specified in CPACS file.");
    }
    return GetXsiTELower_choice2().value();
}

double CCPACSControlSurfaceBorderLeadingEdge::toBorderXsi(double parentXsi) const
{
    // The border coordinate system spans from the leading edge of the wing (xsi=0 of the parent)
    // to the trailing edge of the device (xsi=getXsiTE() of the parent)
    const double xsiTE = getXsiTE();
    CheckXsiTE(xsiTE);
    return 1. - parentXsi / xsiTE;
}

const CTiglUIDManager& CCPACSControlSurfaceBorderLeadingEdge::uidMgr() const
{
    if (GetParent() && GetParent()->GetParent()) {
        return GetParent()->GetParent()->GetUIDManager();
    }
    else {
        throw CTiglError("Missing parent pointer.");
    }
}

const CCPACSWingComponentSegment& ComponentSegment(const CCPACSControlSurfaceBorderLeadingEdge& self)
{
    if (!self.GetParent() || !self.GetParent()->GetParent()) {
        throw CTiglError("Missing parant Pointer");
    }

    const auto& led = self.GetParent()->GetParent();

    return ComponentSegment(*led);
}

} // namespace tigl
