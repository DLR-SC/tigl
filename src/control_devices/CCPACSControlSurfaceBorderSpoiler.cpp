/*
 * Copyright (C) 2026 German Aerospace Center (DLR/SC)
 *
 * Created: 2026 Jan Kleinert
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

#include "CCPACSControlSurfaceBorderSpoiler.h"
#include "CCPACSControlSurfaceOuterShapeSpoiler.h"
#include "CCPACSSpoiler.h"
#include "CControlSurfaceBorderBuilder.h"
#include "ControlSurfaceDeviceHelper.h"
#include "CCPACSWingProfile.h"
#include "CNamedShape.h"
#include "CTiglLogging.h"
#include "tigletaxsifunctions.h"
#include "Debugging.h"

#include <TopoDS.hxx>
#include <cassert>

namespace tigl
{

CCPACSControlSurfaceBorderSpoiler::CCPACSControlSurfaceBorderSpoiler(CCPACSControlSurfaceOuterShapeSpoiler* parent,
                                                                     CTiglUIDManager* uidMgr)
    : generated::CPACSControlSurfaceBorderSpoiler(parent, uidMgr)
{
}

void CCPACSControlSurfaceBorderSpoiler::ReadCPACS(const TixiDocumentHandle& tixiHandle, const std::string& xpath)
{
    generated::CPACSControlSurfaceBorderSpoiler::ReadCPACS(tixiHandle, xpath);

    if (GetLeadingEdgeShape_choice2()) {
        LOG(ERROR) << "The spoiler border at " << xpath
                   << " defines a leadingEdgeShape, which TiGL does not support for spoilers. "
                   << "The spoiler is built with relHeightLE = " << DefaultRelHeightLE << " instead.";
    }
}

TopoDS_Wire CCPACSControlSurfaceBorderSpoiler::GetWire(PNamedShape wingShape, gp_Vec upDir, bool useAirfoil) const
{
    assert(wingShape);

    CTiglControlSurfaceBorderCoordinateSystem coords = GetCoordinateSystem(upDir);

    TopoDS_Wire wire;
    if (useAirfoil) {
        wire = GetAirfoilWire(coords);
    }
    else {
        CControlSurfaceBorderBuilder builder(coords, wingShape->Shape());
        wire = builder.borderSpoiler(GetRelHeightLEOrDefault());
    }

#ifdef DEBUG
    DEBUG_SCOPE(debug);
    debug.dumpShape(wire, "spoiler-border-wire");
#endif

    return wire;
}

TopoDS_Wire CCPACSControlSurfaceBorderSpoiler::GetAirfoilWire(const CTiglControlSurfaceBorderCoordinateSystem& coords) const
{
    if (!GetAirfoil_choice3()) {
        throw CTiglError("The spoiler border has no airfoil.");
    }

    CCPACSWingProfile& profile = uidMgr().ResolveObject<CCPACSWingProfile>(GetAirfoil_choice3()->GetAirfoilUID());
    TopoDS_Wire w              = profile.GetWire();

    const CTiglTransformation total =
        ControlSurfaceDeviceHelper::GetBorderAirfoilTransformation(coords, GetAirfoil_choice3()->GetScalZ());

    return TopoDS::Wire(total.Transform(w));
}

CTiglControlSurfaceBorderCoordinateSystem CCPACSControlSurfaceBorderSpoiler::GetCoordinateSystem(gp_Vec upDir) const
{
    const auto& segment = ComponentSegment(*this);
    const auto& etaLE   = GetEtaLE();
    const auto& etaTE   = GetEtaTE() ? GetEtaTE().value() : GetEtaLE();
    gp_Pnt pLE          = segment.GetPoint(transformEtaToCSOrTed(etaLE, *m_uidMgr), getXsiLE());
    gp_Pnt pTE          = segment.GetPoint(transformEtaToCSOrTed(etaTE, *m_uidMgr), getXsiTE());

    return CTiglControlSurfaceBorderCoordinateSystem(pLE, pTE, upDir);
}

double CCPACSControlSurfaceBorderSpoiler::GetRelHeightLEOrDefault() const
{
    return GetRelHeightLE_choice1() ? GetRelHeightLE_choice1().value() : DefaultRelHeightLE;
}

bool CCPACSControlSurfaceBorderSpoiler::HasAirfoil() const
{
    return GetAirfoil_choice3().is_initialized();
}

double CCPACSControlSurfaceBorderSpoiler::getEtaLE() const
{
    return GetEtaLE().GetEta();
}

double CCPACSControlSurfaceBorderSpoiler::getEtaTE() const
{
    return GetEtaTE() ? GetEtaTE()->GetEta() : getEtaLE();
}

double CCPACSControlSurfaceBorderSpoiler::getXsiLE() const
{
    return GetXsiLE().GetXsi();
}

double CCPACSControlSurfaceBorderSpoiler::getXsiTE() const
{
    return GetXsiTE().GetXsi();
}

const CTiglUIDManager& CCPACSControlSurfaceBorderSpoiler::uidMgr() const
{
    if (!m_uidMgr) {
        throw CTiglError("Missing UID manager.");
    }
    return *m_uidMgr;
}

const CCPACSWingComponentSegment& ComponentSegment(const CCPACSControlSurfaceBorderSpoiler& self)
{
    if (!self.GetParent() || !self.GetParent()->GetParent()) {
        throw CTiglError("Missing parent pointer");
    }
    return ComponentSegment(*self.GetParent()->GetParent());
}

} // namespace tigl
