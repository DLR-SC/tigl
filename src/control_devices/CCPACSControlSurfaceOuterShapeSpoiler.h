#pragma once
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

#include "tigl_internal.h"
#include "generated/CPACSControlSurfaceOuterShapeSpoiler.h"
#include "PNamedShape.h"

#include <gp_Vec.hxx>

namespace tigl
{

/**
 * @brief Outer shape of a spoiler, defined by an inner and an outer border.
 *
 * Without airfoils, each border defines a wedge below the upper skin (see
 * CCPACSControlSurfaceBorderSpoiler). The spoiler is the loft between both borders,
 * intersected with the clean wing.
 *
 * If both borders reference an airfoil, the spoiler is the loft of the two placed
 * airfoils, without an intersection with the wing. If only one border references an
 * airfoil, TiGL logs an error and builds both borders as wedges.
 *
 * Intermediate airfoils are ignored.
 */
class CCPACSControlSurfaceOuterShapeSpoiler : public generated::CPACSControlSurfaceOuterShapeSpoiler
{
public:
    TIGL_EXPORT CCPACSControlSurfaceOuterShapeSpoiler(CCPACSSpoiler* parent, CTiglUIDManager* uidMgr);

    TIGL_EXPORT void ReadCPACS(const TixiDocumentHandle& tixiHandle, const std::string& xpath) override;

    /**
     * Builds and returns the shape of the spoiler.
     *
     * @param wingCleanShape Shape of the wing without control surfaces
     * @param upDir Up direction of the component segment
     */
    TIGL_EXPORT PNamedShape GetLoft(PNamedShape wingCleanShape, gp_Vec upDir) const;

    /**
     * Returns the shape that is cut out of the wing for the spoiler.
     *
     * Its intersection with the wing is the spoiler (see GetLoft).
     *
     * @param wingCleanShape Shape of the wing without control surfaces
     * @param upDir Up direction of the component segment
     */
    TIGL_EXPORT PNamedShape CutoutShape(PNamedShape wingCleanShape, gp_Vec upDir) const;

private:
    /// True, if both borders are built from airfoils
    bool UsesAirfoils() const;
};

} // namespace tigl
