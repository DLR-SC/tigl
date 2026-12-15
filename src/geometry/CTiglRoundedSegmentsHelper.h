/*
* Copyright (C) 2026 German Aerospace Center (DLR/SC)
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

#ifndef CTIGLROUNDEDSEGMENTSHELPER_H
#define CTIGLROUNDEDSEGMENTSHELPER_H

#include "CTiglMakeLoft.h"
#include "CTiglRoundedSegmentSurface.h"
#include "CTiglError.h"
#include "CTiglLogging.h"

#include <boost/optional.hpp>
#include <vector>
#include <string>

namespace tigl
{

/// Rounding distance used at an inner section, if the segment does not define it (see CPACS schema).
/// As it is zero, a missing rounding distance creates a kink at the section.
const double defaultRoundingDistance = 0.;

/**
 * @brief Configures a lofter for the rounded segments lofting algorithm, using the
 * rounding distances stored in a CPACS segments container (wing, fuselage or duct segments).
 *
 * If roundedSegments is false, the lofter is left untouched and the default lofting
 * behavior applies. If any segment defines an inner or outer rounding distance in this case,
 * a warning is logged, as the rounding distances have no effect unless roundedSegments is true.
 * If roundedSegments is true, the lofter is switched to the rounded segments algorithm.
 * In this case, the rounding distances at all inner sections are used, i.e. the
 * outerRoundingDistance of segment i and the innerRoundingDistance of segment i+1.
 * If one of them is not given, defaultRoundingDistance (zero) is used instead. Given values must be
 * within [0, 1], as they are relative to the segment. A zero or missing distance on either side of a
 * section creates a kink, a given non-zero distance on the other side is then ignored (with a warning).
 * For each segment, the sum of both distances must not exceed 1 either, otherwise the surface
 * would fold back onto itself. The innerRoundingDistance of the first segment and the
 * outerRoundingDistance of the last segment lie at the ends of the loft and are not used.
 *
 * @throws CTiglError if a rounding distance is invalid.
 */
template <class SegmentsT>
void ConfigureRoundedSegmentsLoft(CTiglMakeLoft& lofter, const SegmentsT& segments, bool roundedSegments)
{
    lofter.setRoundedSegments(roundedSegments);
    const int nSegments = static_cast<int>(segments.GetSegmentCount());

    if (!roundedSegments) {
        // Print a warning if there are segments that define rounding distances but the attribute is not set for the parent
        std::string segmentsWithDistances;
        for (int i = 1; i <= nSegments; ++i) {
            const auto& segment = segments.GetSegment(i);
            if (segment.GetInnerRoundingDistance() || segment.GetOuterRoundingDistance()) {
                segmentsWithDistances += (segmentsWithDistances.empty() ? "\"" : ", \"") + segment.GetUID() + "\"";
            }
        }
        if (!segmentsWithDistances.empty()) {
            LOG(WARNING) << "Rounding distances are defined for segment(s) " << segmentsWithDistances
                         << ", but the attribute roundedSegments of the parent object is not set to true. "
                         << "The rounding distances are ignored and the segments are not rounded.";
        }
        return;
    }

    std::vector<double> innerRoundingDistance;
    std::vector<double> outerRoundingDistance;
    innerRoundingDistance.reserve(nSegments);
    outerRoundingDistance.reserve(nSegments);

    auto getDistance = [](const boost::optional<double>& value, const std::string& segmentUID,
                          const std::string& name) {
        if (!value) {
            LOG(INFO) << "The " << name << " of segment \"" << segmentUID << "\" is not given. "
                      << "Using the default value of " << defaultRoundingDistance << ", i.e. the section forms a kink.";
            return defaultRoundingDistance;
        }
        if (*value < 0. || *value > 1.) {
            throw CTiglError("Rounded segments are enabled, but the " + name + " of segment \"" + segmentUID +
                             "\" is " + std::to_string(*value) + ". At all inner sections, it must not be "
                             "negative and must not exceed 1 (it is relative to the segment).");
        }
        return *value;
    };

    auto isGivenNonZero = [](const boost::optional<double>& value) {
        return value && !CTiglRoundedSegmentSurface::IsZeroRoundingDistance(*value);
    };

    for (int i = 1; i <= nSegments; ++i) {
        const auto& segment = segments.GetSegment(i);
        // the ends of the loft are not rounded
        double inner = i == 1 ? 0. : getDistance(segment.GetInnerRoundingDistance(), segment.GetUID(), "innerRoundingDistance");
        double outer = i == nSegments ? 0. : getDistance(segment.GetOuterRoundingDistance(), segment.GetUID(), "outerRoundingDistance");

        // a zero or missing distance on one side of the inner section creates a kink, a given non-zero distance on the other side is ignored
        if (i > 1 && CTiglRoundedSegmentSurface::IsKink(outerRoundingDistance.back(), inner)) {
            const auto& previous = segments.GetSegment(i - 1);
            if (isGivenNonZero(previous.GetOuterRoundingDistance()) || isGivenNonZero(segment.GetInnerRoundingDistance())) {
                LOG(WARNING) << "The section between segment \"" << previous.GetUID() << "\" and segment \"" << segment.GetUID()
                             << "\" forms a kink, as one of its rounding distances is zero or not given. "
                             << "The non-zero rounding distance on the other side of the section is ignored.";
            }
        }

        // otherwise the blending regions of the segment overlap and the surface folds back onto itself
        if (inner + outer > 1.) {
            throw CTiglError("The innerRoundingDistance and outerRoundingDistance of segment \"" + segment.GetUID() +
                             "\" sum up to " + std::to_string(inner + outer) + ". The sum must not exceed 1, "
                             "as the distances are relative to the segment.");
        }
        innerRoundingDistance.push_back(inner);
        outerRoundingDistance.push_back(outer);
    }

    lofter.setInnerRoundingDistance(innerRoundingDistance);
    lofter.setOuterRoundingDistance(outerRoundingDistance);
}

/**
 * @brief Returns the number of separate parts of a loft with rounded segments.
 *
 * The loft is split into separate parts at each inner section that forms a kink, i.e. where the
 * rounding distance on either side of the section is zero or missing (see ConfigureRoundedSegmentsLoft).
 * The faces of the loft are ordered by part.
 */
template <class SegmentsT>
int CountRoundedLoftParts(const SegmentsT& segments)
{
    const int nSegments = static_cast<int>(segments.GetSegmentCount());
    int nParts = 1;
    for (int i = 1; i < nSegments; ++i) {
        const double left = segments.GetSegment(i).GetOuterRoundingDistance().get_value_or(defaultRoundingDistance);
        const double right = segments.GetSegment(i + 1).GetInnerRoundingDistance().get_value_or(defaultRoundingDistance);
        if (CTiglRoundedSegmentSurface::IsKink(left, right)) {
            ++nParts;
        }
    }
    return nParts;
}

} // namespace tigl

#endif // CTIGLROUNDEDSEGMENTSHELPER_H
