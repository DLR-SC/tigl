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

#include "CCPACSControlSurfaceOuterShapeSpoiler.h"
#include "CCPACSControlSurfaceBorderSpoiler.h"
#include "CCPACSSpoiler.h"
#include "CNamedShape.h"
#include "CTiglLogging.h"
#include "CBopCommon.h"
#include "Debugging.h"
#include "ControlSurfaceDeviceHelper.h"

#include <BRepOffsetAPI_ThruSections.hxx>

namespace tigl
{

CCPACSControlSurfaceOuterShapeSpoiler::CCPACSControlSurfaceOuterShapeSpoiler(CCPACSSpoiler* parent,
                                                                             CTiglUIDManager* uidMgr)
    : generated::CPACSControlSurfaceOuterShapeSpoiler(parent, uidMgr)
{
}

void CCPACSControlSurfaceOuterShapeSpoiler::ReadCPACS(const TixiDocumentHandle& tixiHandle, const std::string& xpath)
{
    generated::CPACSControlSurfaceOuterShapeSpoiler::ReadCPACS(tixiHandle, xpath);

    if (GetInnerBorder().HasAirfoil() != GetOuterBorder().HasAirfoil()) {
        LOG(ERROR) << "Only one border of the spoiler at " << xpath
                   << " references an airfoil. TiGL ignores the airfoil and builds both borders with relHeightLE.";
    }
}

bool CCPACSControlSurfaceOuterShapeSpoiler::UsesAirfoils() const
{
    return GetInnerBorder().HasAirfoil() && GetOuterBorder().HasAirfoil();
}

PNamedShape CCPACSControlSurfaceOuterShapeSpoiler::GetLoft(PNamedShape wingCleanShape, gp_Vec upDir) const
{
    const std::string& uid = GetParent()->GetUID();
    DLOG(INFO) << "Building " << uid << " loft";

    PNamedShape shapeBox = CutoutShape(wingCleanShape, upDir);
    if (UsesAirfoils()) {
        return shapeBox;
    }

    PNamedShape outerShape = CBopCommon(wingCleanShape, shapeBox);
    return ControlSurfaceDeviceHelper::outerShapeGetLoft(shapeBox, outerShape, uid);
}

PNamedShape CCPACSControlSurfaceOuterShapeSpoiler::CutoutShape(PNamedShape wingCleanShape, gp_Vec upDir) const
{
    const std::string& uid = GetParent()->GetUID();
    DLOG(INFO) << "Building " << uid << " cutter shape";

    const bool useAirfoils = UsesAirfoils();
    TopoDS_Wire innerWire  = GetInnerBorder().GetWire(wingCleanShape, upDir, useAirfoils);
    TopoDS_Wire outerWire  = GetOuterBorder().GetWire(wingCleanShape, upDir, useAirfoils);

    BRepOffsetAPI_ThruSections thrusections(true, true);
    thrusections.AddWire(outerWire);
    thrusections.AddWire(innerWire);
    thrusections.Build();

    PNamedShape cutterShape = PNamedShape(new CNamedShape(thrusections.Shape(), uid.c_str()));
    cutterShape->SetShortName(GetParent()->GetShortName().c_str());

#ifdef DEBUG
    DEBUG_SCOPE(debug);
    debug.dumpShape(cutterShape->Shape(), uid + "_cutter");
#endif

    return cutterShape;
}

} // namespace tigl
