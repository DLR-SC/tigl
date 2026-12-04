/*
* Copyright (C) 2015 German Aerospace Center (DLR/SC)
*
* Created: 2015-11-22 Martin Siggel <Martin.Siggel@dlr.de>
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

%module (package="tigl3") configuration

%include <typemaps.i>
%include <factory.i>
%include common.i
%include math_headers.i
%include TopoDS_headers.i
%include TopLoc_headers.i
%include Geom_headers.i

%import geometry.i
%import core.i

%{
// All includes that are required for the wrapper compilation
#include "CCPACSConfiguration.h"
#include "CCPACSConfigurationManager.h"
#include "CTiglFusePlane.h"
#include "CCPACSFuselage.h"
#include "generated/CPACSFuselageProfiles.h"
#include "CCPACSFuselageProfiles.h"
#include "CCPACSWingProfile.h"
#include "generated/CPACSStandardProfile.h" //TODO: Replace with CCPACSStandardProfile, once it exists.
#include "generated/CPACSMultiSegmentShape.h"
#include "CCPACSFuselageSegments.h"
#include "CCPACSFuselageSections.h"
#include "CCPACSFuselageSection.h"
#include "CCPACSExternalObject.h"
#include "CTiglShapeCache.h"
#include "CTiglError.h"
#include "CCPACSWalls.h"
#include "CCPACSWallPosition.h"
#include "CCPACSWallSegment.h"
#include "CCPACSWingSegment.h"
#include "CCPACSFuselageSegment.h"
#include "CTiglWingConnection.h"
#include "CTiglFuselageConnection.h"
#include "CCPACSWingCell.h"
#include "CCPACSMaterialDefinition.h"
#include "CCPACSACSystems.h"
#include "generated/CPACSGenericSystem.h"
#include "CCPACSGenericSystem.h"
#include "generated/CPACSGenericSystems.h"
#include "CCPACSGenericSystems.h"
#include "CCPACSRotorBladeAttachment.h"
#include "generated/CPACSWingElement.h"
#include "CCPACSWingSectionElement.h"
#include "CCPACSWingSection.h"
#include "generated/CPACSGuideCurveProfileGeometry.h"
#include "CCPACSGuideCurveProfile.h"
#include "generated/CPACSSparSegment.h"
#include "CCPACSWingSparSegment.h"
#include "CCPACSWingRibsDefinition.h"
#include "CCPACSSkinSegment.h"
#include "CCPACSDuctStructure.h"
#include "CCPACSSkin.h"
#include "CTiglWingChordface.h"
#include "CCPACSCrossBeamAssemblyPosition.h"
#include "CCPACSCrossBeamStrutAssemblyPosition.h"
#include "generated/CPACSCrossBeamStrutAssemblyPosition.h"
#include "CCPACSDoorAssemblyPosition.h"
#include "CCPACSLongFloorBeam.h"
#include "CCPACSLongFloorBeamPosition.h"
#include "CCPACSPressureBulkheadAssemblyPosition.h"
#include "generated/CPACSControlSurfaceOuterShapeTrailingEdge.h"
#include "generated/CPACSControlSurfaceOuterShapeLeadingEdge.h"
#include "CCPACSControlSurfaceOuterShapeTrailingEdge.h"
#include "CCPACSControlSurfaceOuterShapeLeadingEdge.h"
#include "generated/CPACSControlSurfaceOuterShapeSpoiler.h"
#include "CCPACSControlSurfaceOuterShapeSpoiler.h"
#include "generated/CPACSControlSurfaceBorderSpoiler.h"
#include "CCPACSControlSurfaceBorderSpoiler.h"
#include "generated/CPACSControlSurfacePath.h"
#include "CCPACSControlSurfaceSteps.h"
#include "generated/CPACSControlSurfaceSteps.h"
#include "generated/CPACSCutOutControlPoints.h"
#include "generated/CPACSControlSurfaceWingCutOut.h"
#include "generated/CPACSControlSurfaceSkinCutOutBorder.h"
#include "generated/CPACSControlSurfaceTracks.h"
#include "generated/CPACSControlSurfaceTrackType.h"
#include "generated/CPACSTrailingEdgeDevice.h"
#include "generated/CPACSLeadingEdgeDevice.h"
#include "generated/CPACSSpoiler.h"
#include "CTiglControlSurfaceTransformation.h"
#include "CCPACSTrailingEdgeDevice.h"
#include "CCPACSLeadingEdgeDevice.h"
#include "CCPACSSpoiler.h"
#include "ControlSurfaceDeviceHelper.h"
#include "generated/CPACSTrailingEdgeDevices.h"
#include "generated/CPACSLeadingEdgeDevices.h"
#include "generated/CPACSSpoilers.h"
#include "CCPACSEnginePylon.h"
#include "CCPACSEnginePosition.h"
#include "generated/CPACSLateralCap_placement.h"
#include "generated/CPACSLateralCap.h"
#include "generated/CPACSBoundingElementUIDs.h"
#include "generated/CPACSStructuralWallElement.h"
#include "generated/CPACSStructuralWallElements.h"
#include "generated/CPACSWalls.h"
#include "generated/CPACSWallPositionUIDs.h"
#include "generated/CPACSWallPosition.h"
#include "generated/CPACSWallPositions.h"
#include "generated/CPACSWallSegment.h"
#include "generated/CPACSWallSegments.h"
#include "generated/CPACSUIDSequence.h"
#include "generated/CPACSWing.h"
#include "CCPACSDucts.h"
#include "CCPACSDuctAssembly.h"
#include "CCPACSDuct.h"
#include "CCPACSNacelleSections.h"
#include "CCPACSRotationCurve.h"
#include "CCPACSNacelleCenterCowl.h"
#include "generated/CPACSNacelleCowl.h"
#include "CCPACSNacelleCowl.h"
#include "generated/CPACSEngine.h"
#include "generated/CPACSEngineNacelle.h"
#include "generated/CPACSNacelleGuideCurves.h"
#include "CCPACSNacelleGuideCurves.h"
#include "CCPACSPositionings.h"
#include "generated/CPACSProfiles.h"
#include "generated/CPACSFuelTanks.h"
#include "generated/CPACSFuelTank.h"
#include "generated/CPACSFuelTankVolume.h"
#include "CCPACSFuelTank.h"
#include "generated/CPACSVessels.h"
#include "generated/CPACSVessel.h"
#include "CCPACSVessel.h"
#include "generated/CPACSVesselStructure.h"
#include "CCPACSVesselStructure.h"
#include "CCPACSFuelTank.h"
#include "CCPACSFrame.h"
#include "CTiglSectionElement.h"
#include "CTiglWingSectionElement.h"
#include "CTiglFuselageSectionElement.h"
#include "generated/CPACSSystemElements.h"
#include "CCPACSComponent.h"
#include "generated/CPACSComponents.h"
#include "generated/CPACSSystemArchitectures.h"
#include "CCPACSSystemArchitecture.h"
#include "generated/CPACSSystemControlDevices.h"
#include "generated/CPACSSystemState.h"
#include "generated/CPACSSystemConnections.h"
#include "CCPACSSystemConnection.h"
#include "generated/CPACSSystemConnection_connectionType.h"
#include "generated/CPACSSystemControlDevices.h"
#include "generated/CPACSSourceTarget.h"
#include "generated/CPACSSourceTarget_externalElement.h"
#include "generated/CPACSAtaChapterList.h"
#include "CTiglWingProfileNACA.h"
#include "generated/CPACSNacaProfile.h"
#include "CTiglNACA4Calculator.h"
#include "CPACSNacaProfile.h"
#include "CCPACSDecksDeck.h"
#include "generated/CPACSDecks.h"
#include "generated/CPACSCabinGeometryContour.h"
#include "CCPACSDeckComponentBase.h"
#include "generated/CPACSFuselageStructuralMounts.h"
#include "generated/CPACSLoftContinuity.h"
#include "CCPACSSkin.h"
%}

%feature("autodoc", "3");

%catch_exceptions()

// rename file methods to python pep8 style
%rename("%(undercase)s", %$isfunction) "";

// The control surface borders have helper getters like getXsiLE() (returning a double) next to
// the generated getters like GetXsiLE() (returning the CPACS iso line). Both would be renamed to
// get_xsi_le, which hides the generated getter. Keep get_xsi_le for the helper and expose the
// generated getter as get_xsi_le_iso_line.
%rename(get_eta_le_iso_line) tigl::generated::CPACSControlSurfaceBorderTrailingEdge::GetEtaLE;
%rename(get_eta_te_iso_line) tigl::generated::CPACSControlSurfaceBorderTrailingEdge::GetEtaTE;
%rename(get_xsi_le_iso_line) tigl::generated::CPACSControlSurfaceBorderTrailingEdge::GetXsiLE;
%rename(get_eta_le_iso_line) tigl::generated::CPACSControlSurfaceBorderLeadingEdge::GetEtaLE;
%rename(get_eta_te_iso_line) tigl::generated::CPACSControlSurfaceBorderLeadingEdge::GetEtaTE;
%rename(get_eta_le_iso_line) tigl::generated::CPACSControlSurfaceBorderSpoiler::GetEtaLE;
%rename(get_eta_te_iso_line) tigl::generated::CPACSControlSurfaceBorderSpoiler::GetEtaTE;
%rename(get_xsi_le_iso_line) tigl::generated::CPACSControlSurfaceBorderSpoiler::GetXsiLE;
%rename(get_xsi_te_iso_line) tigl::generated::CPACSControlSurfaceBorderSpoiler::GetXsiTE;

// wrap optional classes
%boost_optional(tigl::CCPACSWingCSStructure)
%boost_optional(tigl::generated::CPACSSkinSegments)
%boost_optional(tigl::generated::CPACSSkin)
%boost_optional(tigl::CCPACSStringersAssembly)
%boost_optional(tigl::CCPACSFramesAssembly)
%boost_optional(tigl::CCPACSCargoCrossBeamsAssembly)
%boost_optional(tigl::CCPACSCargoCrossBeamStrutsAssembly)
%boost_optional(tigl::CCPACSLongFloorBeamsAssembly)
%boost_optional(tigl::CCPACSPressureBulkheadAssembly)
%boost_optional(tigl::generated::CPACSCargoDoorsAssembly)
%boost_optional(tigl::ECPACSRibRotation_ribRotationReference)
%boost_optional(tigl::generated::CPACSWingRibCell)
%boost_optional(tigl::generated::CPACSCap)
%boost_optional(tigl::CCPACSWingRibsPositioning)
%boost_optional(tigl::CCPACSWingRibExplicitPositioning)
%boost_optional(tigl::generated::CPACSWeb)
%boost_optional(tigl::generated::CPACSSparCells)
%boost_optional(tigl::CCPACSGuideCurves)
%boost_optional(tigl::CCPACSPositionings)
%boost_optional(tigl::CCPACSPositioning)
%boost_optional(tigl::CCPACSWingComponentSegments)
%boost_optional(tigl::CCPACSWingRibsDefinitions)
%boost_optional(tigl::CCPACSWingSpars)
%boost_optional(tigl::generated::CPACSGuideCurve_continuity)
%boost_optional(tigl::CCPACSRectangleProfile)
%boost_optional(tigl::CCPACSStandardProfile)
%boost_optional(tigl::CCPACSWingProfileCST)
%boost_optional(tigl::generated::CPACSNacaProfile)
%boost_optional(tigl::CTiglTransformation)
%boost_optional(tigl::CCPACSRotorHinges)
%boost_optional(tigl::generated::CPACSRotorHub)
%boost_optional(tigl::TiglRotorHubType)
%boost_optional(tigl::generated::CPACSRotor_type)
%boost_optional(tigl::CCPACSFuselages)
%boost_optional(tigl::CCPACSFuselageStructure)
%boost_optional(tigl::generated::CPACSLinkToFileType_format)
%boost_optional(tigl::CCPACSWingCells)
%boost_optional(tigl::generated::CPACSAlignmentCrossBeam)
%boost_optional(tigl::generated::CPACSDoorAssemblyPosition_doorType)
%boost_optional(tigl::CCPACSWingSections)
%boost_optional(tigl::CCPACSWingSegments)
%boost_optional(tigl::CCPACSPositionings)
%boost_optional(tigl::generated::CPACSEnginePylons)
%boost_optional(tigl::CCPACSWingProfiles)
%boost_optional(tigl::CCPACSFuselageProfiles)
%boost_optional(tigl::CCPACSRotorProfiles)
%boost_optional(tigl::CCPACSCurveParamPointMap)
%boost_optional(tigl::CCPACSCurvePointListXYZ)
%boost_optional(tigl::CTiglMassInertia)
%boost_optional(tigl::CTiglPoint)
%boost_optional(tigl::generated::CPACSFuselageStructuralMounts)

// ---------------- Other ------------------------------//
%boost_optional(tigl::CCPACSEtaIsoLine)
%boost_optional(tigl::CCPACSMaterialDefinition)
%boost_optional(tigl::CCPACSEtaXsiPoint)
%boost_optional(tigl::CCPACSCurvePoint)
// Rename due to naming conflict between enums TiglContinuity and generated CPACSLoftContinuity
%rename(CPACSLoftContinuity_C0) tigl::generated::C0;
%rename(CPACSLoftContinuity_C2) tigl::generated::C2;

%include "generated/CPACSXsiIsoLine.h"
%include "generated/CPACSEtaIsoLine.h"
%include "CCPACSEtaIsoLine.h"
%include "CCPACSXsiIsoLine.h"
%include "generated/CPACSEtaXsiPoint.h"
%include "CCPACSEtaXsiPoint.h"
%include "generated/CPACSCurvePoint.h"
%include "CCPACSCurvePoint.h"

%include "generated/CPACSMaterialDefinition.h"
%include "CCPACSMaterialDefinition.h"
%include "generated/CPACSCap.h"

%include "CTiglMassInertia.h"
%include "CTiglPoint.h"

%include "generated/CPACSDoubleVectorBase.h"

// -------------- Fuselage Walls, Compartments -------------//
%boost_optional(tigl::generated::CPACSCompartments)
%include "generated/CPACSCompartments.h"
%include "generated/CPACSLateralCap_placement.h"
%boost_optional(tigl::generated::CPACSLateralCap)
%include "generated/CPACSLateralCap.h"
%boost_optional(tigl::generated::CPACSBoundingElementUIDs)
%include "generated/CPACSBoundingElementUIDs.h"
%include "generated/CPACSStructuralWallElement.h"
%include "generated/CPACSStructuralWallElements.h"
%include "generated/CPACSWallPositionUIDs.h"
%include "generated/CPACSWallPosition.h"
%include "generated/CPACSWallPositions.h"
%include "generated/CPACSWallSegment.h"
%include "generated/CPACSWallSegments.h"
%boost_optional(tigl::CCPACSWalls)
%boost_optional(tigl::generated::CPACSWalls)
%boost_optional(tigl::CCPACSWallPosition)
%boost_optional(tigl::CCPACSWallSegment)
%include "generated/CPACSWalls.h"
%include "CCPACSWalls.h"
%include "CCPACSWallPosition.h"
%include "CCPACSWallSegment.h"

// ----------------- Engines ---------------------------//
%boost_optional(tigl::generated::CPACSEngines)
%boost_optional(tigl::generated::CPACSEngineNacelle)
%boost_optional(tigl::CCPACSNacelleCowl)
%boost_optional(tigl::CCPACSNacelleCenterCowl)
%boost_optional(tigl::CCPACSEnginePositions)
%include "generated/CPACSEnginePositions.h"
%include "CCPACSEnginePositions.h"
%include "generated/CPACSEnginePosition.h"
%include "CCPACSEnginePosition.h"
%include "generated/CPACSNacelleCenterCowl.h"
%include "CCPACSNacelleCenterCowl.h"
%include "generated/CPACSNacelleSections.h"
%include "CCPACSNacelleSections.h"
%include "generated/CPACSRotationCurve.h"
%include "CCPACSRotationCurve.h"
%include "generated/CPACSNacelleGuideCurves.h"
%include "CCPACSNacelleGuideCurves.h"
namespace tigl {
    class CCPACSNacelleCowl;
}
%include "generated/CPACSEngineNacelle.h"
%include "generated/CPACSNacelleCowl.h"
%include "CCPACSNacelleCowl.h"
%include "generated/CPACSEngine.h"
%include "generated/CPACSEngines.h"

%boost_optional(tigl::generated::CPACSNacelleProfiles)
%include "generated/CPACSNacelleProfiles.h"

// ---------------- Control surfaces ------------------ //
%boost_optional(tigl::generated::CPACSControlSurfaceTrackType_trackSubType)
%boost_optional(tigl::generated::CPACSTrackFairing)
%boost_optional(tigl::generated::CPACSTrackStrut2)
%boost_optional(tigl::generated::CPACSTrackStrut1)
%boost_optional(tigl::generated::CPACSTrackCar)
%boost_optional(tigl::generated::CPACSTrackStructure)
%boost_optional(tigl::generated::CPACSTrackActuator)
%boost_optional(tigl::generated::CPACSControlSurfaceWingCutOut)
%boost_optional(tigl::generated::CPACSControlSurfaceContours)
%boost_optional(tigl::generated::CPACSCutOutProfiles)
%boost_optional(tigl::generated::CPACSContourReference)
%boost_optional(tigl::generated::CPACSLeadingEdgeShape)
%boost_optional(tigl::generated::CPACSLeadingEdgeHollow)
%boost_optional(tigl::generated::CPACSCutOutControlPoints)
%boost_optional(tigl::generated::CPACSControlSurfaceSkinCutOutBorder)
%boost_optional(tigl::generated::CPACSTrailingEdgeDevices)
%boost_optional(tigl::generated::CPACSLeadingEdgeDevices)
%boost_optional(tigl::generated::CPACSSpoilers)
%boost_optional(tigl::CCPACSControlSurfaces)
%boost_optional(tigl::CPACSControlSurfaceWingCutOut)
%boost_optional(tigl::generated::CPACSControlSurfaceTracks)
%boost_optional(tigl::generated::CPACSCutOutControlPoints)

namespace tigl
{
    class CCPACSWingCSStructure;
}
%include "generated/CPACSTrackSecondaryStructure.h"
%include "generated/CPACSTrackJointPositions.h"
%include "generated/CPACSTrackStruts.h"
%include "generated/CPACSTrackStructure.h"
%include "generated/CPACSTrackActuator.h"
%include "generated/CPACSControlSurfaceTrackType_trackSubType.h"
%include "generated/CPACSControlSurfaceTrackType_trackType.h"
%include "generated/CPACSControlSurfaceTrackType.h"
%include "generated/CPACSOuterCutOutProfile.h"
%include "generated/CPACSCutOutProfiles.h"
%include "generated/CPACSControlSurfaceSkinCutOut.h"
%include "generated/CPACSControlSurfaceTracks.h"
%include "generated/CPACSControlSurfaceContours.h"
%include "generated/CPACSContourReference.h"
%include "generated/CPACSLeadingEdgeShape.h"
%include "generated/CPACSLeadingEdgeHollow.h"
%include "generated/CPACSCutOutControlPoint.h"
%include "generated/CPACSCutOutControlPoints.h"
%include "CCPACSControlSurfaceSteps.h"
%include "generated/CPACSControlSurfaceSteps.h"
%include "generated/CPACSControlSurfaceHingePoint.h"
%include "generated/CPACSControlSurfaceSkinCutOutBorder.h"
%include "generated/CPACSCutOutControlPoints.h"
%include "generated/CPACSControlSurfacePath.h"
%include "CTiglControlSurfaceTransformation.h"
%include "CTiglControlSurfaceBorderCoordinateSystem.h"
%ignore ComponentSegment(const CCPACSControlSurfaceBorderTrailingEdge&);
%ignore ComponentSegment(const CCPACSControlSurfaceBorderLeadingEdge&);
%ignore ComponentSegment(const CCPACSControlSurfaceBorderSpoiler&);
%include "generated/CPACSControlSurfaceBorderTrailingEdge.h"
%include "generated/CPACSControlSurfaceBorderLeadingEdge.h"
%include "CCPACSControlSurfaceBorderTrailingEdge.h"
%include "CCPACSControlSurfaceBorderLeadingEdge.h"
%include "generated/CPACSControlSurfaceBorderSpoiler.h"
%include "CCPACSControlSurfaceBorderSpoiler.h"
%include "generated/CPACSControlSurfaceOuterShapeTrailingEdge.h"
%include "generated/CPACSControlSurfaceOuterShapeLeadingEdge.h"
%include "CCPACSControlSurfaceOuterShapeTrailingEdge.h"
%include "CCPACSControlSurfaceOuterShapeLeadingEdge.h"
%include "generated/CPACSControlSurfaceOuterShapeSpoiler.h"
%include "CCPACSControlSurfaceOuterShapeSpoiler.h"
%include "generated/CPACSControlSurfacePath.h"
%include "generated/CPACSControlSurfaceTracks.h"
%include "CPACSControlSurfaceWingCutOut.h"
%include "generated/CPACSTrailingEdgeDevice.h"
%include "generated/CPACSLeadingEdgeDevice.h"
%include "generated/CPACSSpoiler.h"
%ignore ComponentSegment(const CCPACSTrailingEdgeDevice&);
%ignore ComponentSegment(const CCPACSLeadingEdgeDevice&);
%ignore ComponentSegment(CCPACSTrailingEdgeDevice&);
%ignore ComponentSegment(CCPACSLeadingEdgeDevice&);
%ignore ComponentSegment(const CCPACSSpoiler&);
%ignore ComponentSegment(CCPACSSpoiler&);
%include "CCPACSTrailingEdgeDevice.h"
%include "CCPACSLeadingEdgeDevice.h"
%include "CCPACSSpoiler.h"
%include "generated/CPACSTrailingEdgeDevices.h"
%include "generated/CPACSLeadingEdgeDevices.h"
%include "generated/CPACSSpoilers.h"
%include "generated/CPACSControlSurfaces.h"
%include "CCPACSControlSurfaces.h"
%include "ControlSurfaceDeviceHelper.h"

// --------------- Fuselage structure -----------------//

%apply double *OUTPUT { double* eta, double* xsi };
%include "CTiglStringerFrameBorderedObject.h"
%include "generated/CPACSSkinSegment.h"
%include "CCPACSSkinSegment.h"
%boost_optional(tigl::CCPACSSkin)
%include "generated/CPACSSkin.h"
%include "CCPACSSkin.h"
%include "generated/CPACSCargoDoorsAssembly.h"
%include "generated/CPACSPressureBulkheadAssembly.h"
%include "CCPACSPressureBulkheadAssembly.h"
%include "generated/CPACSLongFloorBeamsAssembly.h"
%include "CCPACSLongFloorBeamsAssembly.h"
%include "generated/CPACSCargoCrossBeamStrutsAssembly.h"
%include "CCPACSCargoCrossBeamStrutsAssembly.h"
%include "generated/CPACSCargoCrossBeamsAssembly.h"
%include "CCPACSCargoCrossBeamsAssembly.h"
%include "generated/CPACSAlignmentCrossBeam.h"
%include "generated/CPACSCrossBeamAssemblyPosition.h"
%include "CCPACSCrossBeamAssemblyPosition.h"
%include "generated/CPACSCrossBeamStrutAssemblyPosition.h"
%include "CCPACSCrossBeamStrutAssemblyPosition.h"
%include "generated/CPACSPressureBulkheadAssemblyPosition.h"
%include "CCPACSPressureBulkheadAssemblyPosition.h"
%include "generated/CPACSFramesAssembly.h"
%include "CCPACSFramesAssembly.h"
%include "generated/CPACSStringersAssembly.h"
%include "CCPACSStringersAssembly.h"
%include "generated/CPACSSkinSegments.h"
%include "generated/CPACSSkin.h"
%include "generated/CPACSFuselageStructuralMounts.h"
%include "generated/CPACSFuselageStructure.h"
%include "CCPACSFuselageStructure.h"
%include "generated/CPACSFuselageSegments.h"
%include "CCPACSFuselageSegments.h"
%include "generated/CPACSFuselageSections.h"
%include "CCPACSFuselageSections.h"
%include "generated/CPACSMultiSegmentShape.h"
%include "generated/CPACSLoftContinuity.h"

%include "generated/CPACSWingSkin.h"
%include "CPACSRotor_type.h"
%include "TiglRotorHubType.h"
%include "CTiglRelativelyPositionedComponent.h"
%include "CTiglAttachedRotorBlade.h"
%include "CPACSRotorHubHinge_type.h"


//  ---------------- Decks ------------------ //

%boost_optional(tigl::CCPACSDecks)
%boost_optional(tigl::CCPACSCabinGeometry)
%boost_optional(tigl::CCPACSSeatModules)
%boost_optional(tigl::CCPACSCabinAisles)
%boost_optional(tigl::CCPACSCabinSpaces)
%boost_optional(tigl::CCPACSSidewallPanels)
%boost_optional(tigl::CCPACSLuggageCompartments)
%boost_optional(tigl::CCPACSCeilingPanels)
%boost_optional(tigl::CCPACSGalleys)
%boost_optional(tigl::CCPACSGenericFloorModules)
%boost_optional(tigl::CCPACSLavatories)
%boost_optional(tigl::CCPACSClassDividers)
%boost_optional(tigl::CCPACSCargoContainers)
%boost_optional(tigl::CCPACSDeckDoors)

%include "generated/CPACSDecks.h"

%include "generated/CPACSCabinGeometryContour.h"
%include "generated/CPACSCabinGeometryContours.h"
%include "generated/CPACSCabinGeometry.h"
%include "generated/CPACSDecksDeck_deckType.h"

%ignore tigl::generated::CPACSSeatModules::GetSeatModules;
%ignore tigl::generated::CPACSCabinAisles::GetCabinAisles;
%ignore tigl::generated::CPACSCabinSpaces::GetCabinSpaces;
%ignore tigl::generated::CPACSSidewallPanels::GetSidewallPanels;
%ignore tigl::generated::CPACSLuggageCompartments::GetLuggageCompartments;
%ignore tigl::generated::CPACSCeilingPanels::GetCeilingPanels;
%ignore tigl::generated::CPACSGalleys::GetGalleys;
%ignore tigl::generated::CPACSGenericFloorModules::GetGenericFloorModules;
%ignore tigl::generated::CPACSLavatories::GetLavatorys;
%ignore tigl::generated::CPACSClassDividers::GetClassDividers;
%ignore tigl::generated::CPACSCargoContainers::GetCargoContainers;
%ignore tigl::generated::CPACSDeckDoors::GetDeckDoors;

%include "generated/CPACSSeatModules.h"
%include "generated/CPACSCabinAisles.h"
%include "generated/CPACSCabinSpaces.h"
%include "generated/CPACSSidewallPanels.h"
%include "generated/CPACSLuggageCompartments.h"
%include "generated/CPACSCeilingPanels.h"
%include "generated/CPACSGalleys.h"
%include "generated/CPACSGenericFloorModules.h"
%include "generated/CPACSLavatories.h"
%include "generated/CPACSClassDividers.h"
%include "generated/CPACSCargoContainers.h"
%include "generated/CPACSDeckDoors.h"
%include "CCPACSDeckComponentBase.h"

%include "generated/CPACSDecksDeck.h"
%include "CCPACSDecksDeck.h"

// --------------- Fuselage tanks -----------------//
%boost_optional(tigl::generated::CPACSVessels)
%boost_optional(tigl::CCPACSVessels)
%boost_optional(tigl::generated::CPACSFuelTanks)
%boost_optional(tigl::CCPACSFuelTanks)
%boost_optional(tigl::generated::CPACSFuelTankVolume)
%boost_optional(tigl::CCPACSVesselStructure)

namespace tigl {
class CCPACSFuselageSegments;
}

%include "generated/CPACSIsotensoidDome.h"
%include "generated/CPACSTorisphericalDome.h"
%include "generated/CPACSEllipsoidDome.h"
%include "generated/CPACSDomeType.h"
%include "generated/CPACSVesselStructure.h"
%include "CCPACSVesselStructure.h"
%include "CTiglFuselageConnection.h"
%include "CCPACSFuselageSegment.h"
%include "CCPACSFuselageSegments.h"
%include "generated/CPACSFuelTankVolume.h"
%include "generated/CPACSVessels.h"
%include "generated/CPACSVessel.h"
%include "CCPACSVessel.h"
%include "generated/CPACSFuelTanks.h"
%include "generated/CPACSFuelTank.h"
%include "CCPACSFuelTank.h"

// -------------------- Wing Structure -------------------//

namespace tigl {
class CCPACSWingCSStructure;
class CCPACSWingSparSegment;
class CCPACSWingRibsPositioning;
}
%include "generated/CPACSWingRibExplicitPositioning.h"
%include "CCPACSWingRibExplicitPositioning.h"
%include "generated/CPACSRibRotation.h"
%include "CCPACSWingRibRotation.h"
%include "generated/CPACSRibCrossingBehaviour.h"
%include "generated/CPACSWingRibsPositioning.h"
%include "CCPACSWingRibsPositioning.h"
%include "generated/CPACSWingRibCell.h"
%include "generated/CPACSWingRibCrossSection.h"
%include "CCPACSWingRibCrossSection.h"
%include "generated/CPACSWingRibsDefinition.h"
%include "CCPACSWingRibsDefinition.h"
%include "generated/CPACSSparPositionUIDs.h"
%include "CCPACSWingSparPositionUIDs.h"
%include "generated/CPACSSparCells.h"
%include "generated/CPACSWeb.h"
%include "generated/CPACSSparCrossSection.h"
%include "generated/CPACSSparPositions.h"
%include "generated/CPACSSparSegments.h"
%include "generated/CPACSSparSegment.h"
%include "CCPACSWingSparSegments.h"

%apply double &OUTPUT { double& eta, double& xsi };
%include "CCPACSWingSparSegment.h"
%include "CCPACSWingSparPositions.h"
%include "CTiglWingStructureReference.h"
%clear double& eta, double& xsi;

%include "generated/CPACSWingSpar.h"
%include "CCPACSWingSpars.h"
%include "generated/CPACSWingRibsDefinitions.h"
%include "CCPACSWingRibsDefinitions.h"
%include "generated/CPACSCellPositioningSpanwise.h"
%include "CCPACSWingCellPositionSpanwise.h"
%include "generated/CPACSCellPositioningChordwise.h"
%include "CCPACSWingCellPositionChordwise.h"
%include "EtaXsi.h"
%include "generated/CPACSWingCell.h"
%include "CCPACSWingCell.h"
%include "generated/CPACSWingShell.h"
%include "CCPACSWingShell.h"
%template (WingComponentSegmentTemplate) tigl::CTiglAbstractSegment<tigl::CCPACSWingComponentSegment>;
%include "generated/CPACSComponentSegment.h"

%apply double &OUTPUT { double& eta, double& xsi, double& errorDistance};
%include "CCPACSWingComponentSegment.h"
%clear double& eta, double& xsi, double& errorDistance;

%include "generated/CPACSWingComponentSegmentStructure.h"
%include "CCPACSWingCSStructure.h"

// -------------------- Wing -------------------//
%boost_optional(tigl::CCPACSProfiles)

%include "generated/CPACSPositionings.h"
%include "CCPACSPositionings.h"
%include "generated/CPACSComponentSegments.h"
%include "CCPACSWingComponentSegments.h"
%include "CCPACSPositioning.h"
// We have to rename the enums since they collide with those from tigl.h
%rename(GuideCurve_C0) tigl::generated::C0;
%rename(GuideCurve_C1_from_previous) tigl::generated::C1_from_previous;
%rename(GuideCurve_C2_from_previous) tigl::generated::C2_from_previous;
%rename(GuideCurve_C1_to_previous) tigl::generated::C1_to_previous;
%rename(GuideCurve_C2_to_previous) tigl::generated::C2_to_previous;
%include "CPACSGuideCurve_continuity.h"
%include "generated/CPACSGuideCurve.h"
%include "generated/CPACSGuideCurves.h"
%include "CCPACSGuideCurve.h"
%include "CCPACSGuideCurves.h"
%include "generated/CPACSCst2D.h"
%include "ITiglWingProfileAlgo.h"
%include "generated/CPACSPosExcl0DoubleBase.h"
%include "generated/CPACSRectangleProfile.h"
%include "generated/CPACSStandardProfile.h" //TODO: Need to replace with implementation CCPACSStandardProfile.h, once it exists.
%include "CCPACSWingProfileCST.h"
%include "PTiglWingProfileAlgo.h"
%include "generated/CPACSFuselageElements.h"
%include "generated/CPACSNacaProfile.h"
%include "CCPACSFuselageSectionElements.h"
%include "generated/CPACSCurveParamPointMap.h"
%include "CCPACSCurveParamPointMap.h"
%include "generated/CPACSCurvePointListXYZ.h"
%include "CCPACSCurvePointListXYZ.h"
%include "generated/CPACSProfileGeometry.h"
%include "CTiglNACA4Calculator.h"
%include "generated/CPACSNacaProfile.h"
%include "CCPACSWingProfile.h"
%include "CCPACSFuselageProfile.h"
%include "CTiglSectionElement.h"
%include "CTiglFuselageSectionElement.h"
%include "CTiglWingSectionElement.h"
%include "CTiglWingConnection.h"
%include "CTiglFuselageConnection.h"
%include "generated/CPACSWingElements.h"
%include "CCPACSWingSectionElements.h"
%include "generated/CPACSWingElement.h"
%include "CCPACSWingSectionElement.h"
%include "generated/CPACSFuselageElement.h"
%include "CCPACSFuselageSectionElement.h"
%include "generated/CPACSWingSection.h"
%include "CCPACSWingSection.h"
%include "generated/CPACSFuselageSection.h"
%include "CCPACSFuselageSection.h"
%include "CCPACSWingSections.h"
%include "generated/CPACSWingElements.h"
%include "CCPACSWingSectionElements.h"
%include "generated/CPACSFuselageElements.h"
%include "CCPACSFuselageSectionElements.h"
%include "generated/CPACSGuideCurveProfileGeometry.h"
%include "CCPACSGuideCurveProfile.h"
%include "generated/CPACSWingSegment.h"


%template (WingSegmentTemplate) tigl::CTiglAbstractSegment<tigl::CCPACSWingSegment>;
%apply double &OUTPUT { double& eta, double& xsi };
%include "CCPACSWingSegment.h"
%clear double& eta, double& xsi;

%include "generated/CPACSFuselageSegment.h"
%template (FuselageSegmentTemplate) tigl::CTiglAbstractSegment<tigl::CCPACSFuselageSegment>;
%include "CCPACSFuselageSegment.h"
%include "generated/CPACSWingAirfoils.h"
%include "CCPACSWingProfiles.h"
%include "CTiglRelativelyPositionedComponent.h"
%include "generated/CPACSWing.h"

%apply double& OUTPUT { double& mac_chord, double& mac_x, double& mac_y, double& mac_z };
%apply bool& OUTPUT { double& onTop };
%include "CCPACSWing.h"
%clear double &mac_chord, double &mac_x, double &mac_y, double &mac_z;
%clear bool& onTop;

%include "generated/CPACSWings.h"
%include "CCPACSWings.h"
%include "generated/CPACSRotorHubHinge.h"
%include "CCPACSRotorHinge.h"
%include "generated/CPACSRotorBladeAttachment.h"
%include "CCPACSRotorBladeAttachment.h"
%include "generated/CPACSRotorHub.h"
%include "CCPACSRotorHub.h"
%include "generated/CPACSRotor.h"
%include "CCPACSRotor.h"
%include "generated/CPACSRotors.h"
%include "CCPACSRotors.h"
%include "generated/CPACSFuselageProfiles.h"
%include "generated/CPACSFuselage.h"
%include "CCPACSFuselage.h"
%include "generated/CPACSFuselages.h"
%include "CCPACSFuselages.h"
%include "TiglFarFieldType.h"
%include "generated/CPACSCellPositioningSpanwise.h"
%include "generated/CPACSCellPositioningChordwise.h"
%include "CCPACSWingCellPositionSpanwise.h"
%include "CCPACSWingCellPositionChordwise.h"
%include "generated/CPACSWingCell.h"
%include "CCPACSWingCell.h"
%include "generated/CPACSWingCells.h"
%include "CCPACSWingCells.h"
%include "generated/CPACSWingShell.h"
%include "CCPACSWingShell.h"
%include "CCPACSFarField.h"
%include "generated/CPACSLinkToFileType_format.h"
%include "generated/CPACSLinkToFile.h"
%include "generated/CPACSGenericGeometricComponent.h"
%include "CCPACSExternalObject.h"
%include "CTiglWingSegmentList.h"
%include "CTiglWingChordface.h"
%boost_optional(tigl::generated::CPACSCurveProfiles)
%include "generated/CPACSCurveProfiles.h"
%boost_optional(tigl::CCPACSStructuralProfiles)
%include "generated/CPACSStructuralProfiles.h"
%boost_optional(tigl::CCPACSGuideCurveProfiles)
%boost_optional(tigl::CCPACSRotorProfiles)
%include "generated/CPACSGuideCurveProfiles.h"
%include "generated/CPACSRotorAirfoils.h"
%include "CCPACSRotorProfiles.h"
%include "generated/CPACSProfiles.h"

// ---- Engine Pylon -- //
%include "generated/CPACSEnginePylon.h"
%include "CCPACSEnginePylon.h"
%include "generated/CPACSEnginePylons.h"

//  ---------------- Systems ------------------ //
namespace tigl {
class CCPACSGenericSystem;
class CCPACSSystemElements;
}

%boost_optional(tigl::CCPACSSystemElements)
%boost_optional(tigl::CCPACSGenericSystems)
%boost_optional(tigl::CPACSUIDSequence)
%boost_optional(tigl::CTiglPoint)
%boost_optional(tigl::CTiglMassInertia)
%boost_optional(tigl::CCPACSComponents)
%boost_optional(tigl::CCPACSComponent)

%ignore tigl::generated::CPACSComponents::GetComponents;

%boost_optional(tigl::CCPACSSystemArchitectures)
%boost_optional(tigl::CCPACSSystemConnections)
%boost_optional(tigl::CCPACSSystemControlDevices)
%boost_optional_enum(tigl::ECPACSSourceTarget_externalElement)

%include "generated/CPACSUIDSequence.h"
%include "generated/CPACSComponent.h"
%include "CCPACSComponent.h"

%template(CCPACSComponentConstPtrVector) std::vector<const tigl::CCPACSComponent*>;

%include "generated/CPACSAtaChapterList.h"
%include "generated/CPACSSourceTarget_externalElement.h"
%include "generated/CPACSSourceTarget.h"
%include "generated/CPACSSystemState.h"
%include "generated/CPACSSystemControlDevices.h"
%include "generated/CPACSSystemConnection_connectionType.h"
%include "generated/CPACSSystemConnection.h"
%include "CCPACSSystemConnection.h"
%include "generated/CPACSSystemConnections.h"

%include "generated/CPACSComponents.h"
%include "generated/CPACSGenericSystem.h"
%include "CCPACSGenericSystem.h"
%include "generated/CPACSGenericSystems.h"
%include "CCPACSGenericSystems.h"
%include "generated/CPACSSystems.h"
%include "CCPACSACSystems.h"
%include "generated/CPACSSystemArchitecture.h"
%include "CCPACSSystemArchitecture.h"
%include "generated/CPACSSystemArchitectures.h"

//  ---------------- Ducts ------------------ //

%boost_optional(tigl::CCPACSTransformation)
%boost_optional(tigl::CCPACSDucts)
%boost_optional(tigl::CPACSUIDSequence)
%include "generated/CPACSUIDSequence.h"
%include "CCPACSDucts.h"
%include "CCPACSDuctAssembly.h"
%include "CCPACSDuct.h"

// CTiglUIDManager::GetGeometricComponent returns the interface type ITiglGeometricComponent
// In the target language, we want to get the concrete type back
%factory(tigl::ITiglGeometricComponent& tigl::CTiglUIDManager::GetGeometricComponent,
         tigl::CCPACSFuselage,
         tigl::CCPACSFuselageSegment,
         tigl::CCPACSWallSegment,
         tigl::CCPACSWing,
         tigl::CCPACSWingSegment,
         tigl::CCPACSWingComponentSegment,
         tigl::CTiglWingChordface,
         tigl::CCPACSExternalObject,
         tigl::CCPACSGenericSystem,
         tigl::CCPACSRotor,
         tigl::CTiglAttachedRotorBlade,
         tigl::CCPACSCrossBeamAssemblyPosition,
         tigl::CCPACSCrossBeamStrutAssemblyPosition,
         tigl::CCPACSDoorAssemblyPosition,
         tigl::CCPACSLongFloorBeam,
         tigl::CCPACSPressureBulkheadAssemblyPosition,
         tigl::CCPACSWingCell,
         tigl::CCPACSWingRibsDefinition,
         tigl::CCPACSWingSparSegment,
         tigl::CCPACSEnginePylon,
         tigl::CCPACSTrailingEdgeDevice,
         tigl::CCPACSLeadingEdgeDevice,
         tigl::CCPACSSpoiler,
         tigl::CCPACSDuct,
         tigl::CCPACSDuctAssembly,
         tigl::CCPACSFuelTank,
         tigl::CCPACSVessel,
         tigl::CCPACSComponent,
         tigl::CCPACSDecksDeck,
         tigl::CCPACSDeckComponentBase
);

namespace tigl
{
typedef std::map<const std::string, ITiglGeometricComponent*> ShapeContainerType;
typedef std::map<const std::string, CTiglRelativelyPositionedComponent*> RelativeComponentContainerType;

class CTiglUIDManager
{
public:
    CTiglUIDManager();
    bool IsUIDRegistered(const std::string& uid) const;
    bool TryUnregisterObject(const std::string& uid);
    void UnregisterObject(const std::string& uid);
    bool HasGeometricComponent(const std::string& uid) const;
    ITiglGeometricComponent& GetGeometricComponent(const std::string& uid) const;
    CTiglRelativelyPositionedComponent* GetParentGeometricComponent(const std::string& uid) const;
    const RelativeComponentContainerType& GetRootGeometricComponents() const;
    void SetParentComponents();
    const ShapeContainerType& GetShapeContainer() const;
    void Clear();
};
} // namespace tigl

%include "CTiglShapeCache.h"
%include "generated/CPACSRotorAirfoils.h"
%include "CCPACSRotorProfiles.h"
%include "CCPACSConfiguration.h"
%include "CCPACSConfigurationManager.h"
%include "CTiglFusePlane.h"
%include "generated/CPACSDoorAssemblyPosition_doorType.h"
%include "generated/CPACSDoorAssemblyPosition.h"
%include "CCPACSDoorAssemblyPosition.h"
%include "generated/CPACSLongFloorBeam.h"
%include "CCPACSLongFloorBeam.h"

%clear double* eta, double* xsi;

// ---------------------- Eta / Xsi Functions ---------------------- //

%include "tigletaxsifunctions.h"
