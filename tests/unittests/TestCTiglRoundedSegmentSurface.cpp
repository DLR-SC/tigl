#include "CCPACSWingSection.h"
#include "CTiglRoundedSegmentSurface.h"
#include "Debugging.h"
#include "test.h"
#include "testUtils.h"
#include "tigl.h"
#include "tiglcommonfunctions.h"
#include "tixi.h"

#include "CCPACSConfigurationManager.h"

#include "CTiglMakeLoft.h"
#include "CTiglRoundedSegmentsHelper.h"
#include "CTiglError.h"
#include "CCPACSConfigurationManager.h"
#include "CCPACSWing.h"
#include "CCPACSWingSegment.h"

#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepCheck_Analyzer.hxx>
#include <BRep_Builder.hxx>
#include <BRepTools.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <Geom_BSplineCurve.hxx>
#include <TopoDS.hxx>
#include <GeomConvert.hxx>
#include <TopoDS_Edge.hxx>
#include <TopExp.hxx>
#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepBuilderAPI_MakeWire.hxx>
#include "CCPACSCurvePointListXYZ.h"
#include "CCPACSCurveParamPointMap.h"
#include "CCPACSDucts.h"
#include "CCPACSDuct.h"
#include "CCPACSFuselage.h"
#include "CCPACSFuselageSegment.h"
#include "CNamedShape.h"

#include <BRepGProp.hxx>
#include <BRepExtrema_DistShapeShape.hxx>
#include <GProp_GProps.hxx>
#include <TColgp_Array1OfPnt.hxx>
#include <TColStd_Array1OfReal.hxx>
#include <TColStd_Array1OfInteger.hxx>

#include <algorithm>
#include <cmath>
#include <functional>
#include <string>


TEST(TestCTiglRoundedSegmentSurface, make_minimal_Shape)
{
    std::vector<Handle(Geom_Curve)> profileCurves;
    //Create Profile Curves Vector
    TColgp_HArray1OfPnt u_poles(1,7);
    u_poles.SetValue(1,gp_Pnt(1., 0., 0.));
    u_poles.SetValue(2,gp_Pnt(0.66, 0., -0.015));
    u_poles.SetValue(3,gp_Pnt(0., 0., -0.1));
    u_poles.SetValue(4,gp_Pnt(0., 0., 0.));
    u_poles.SetValue(5,gp_Pnt(0., 0., 0.1));
    u_poles.SetValue(6,gp_Pnt(0.33, 0., 0.05));
    u_poles.SetValue(7,gp_Pnt(1., 0., 0.));

    TColgp_HArray1OfPnt u1_poles(1,7);
    u1_poles.SetValue(1,gp_Pnt(1., 0., 0.));
    u1_poles.SetValue(2,gp_Pnt(0.66, 0., -0.015));
    u1_poles.SetValue(3,gp_Pnt(0., 0., -0.1));
    u1_poles.SetValue(4,gp_Pnt(0., 0., 0.));
    u1_poles.SetValue(5,gp_Pnt(0., 0., 0.1));
    u1_poles.SetValue(6,gp_Pnt(0.33, 0., 0.05));
    u1_poles.SetValue(7,gp_Pnt(1., 0., 0.));

    TColgp_HArray1OfPnt u2_poles(1,7);
    u2_poles.SetValue(1,gp_Pnt(1., 0., 0.));
    u2_poles.SetValue(2,gp_Pnt(0.66, 0., -0.015));
    u2_poles.SetValue(3,gp_Pnt(0., 0., -0.1));
    u2_poles.SetValue(4,gp_Pnt(0., 0., 0.));
    u2_poles.SetValue(5,gp_Pnt(0., 0., 0.1));
    u2_poles.SetValue(6,gp_Pnt(0.33, 0., 0.05));
    u2_poles.SetValue(7,gp_Pnt(1., 0., 0.));


    TColStd_Array1OfReal u_knots(1,3);
    u_knots.SetValue(1,-1.);
    u_knots.SetValue(2,0.);
    u_knots.SetValue(3,1.);

    TColStd_Array1OfInteger u_mults(1,3);
    u_mults.SetValue(1,4);
    u_mults.SetValue(2,3);
    u_mults.SetValue(3,4);

    int u_degree = 3;

    //Create three profiles for the loft
    auto profile_root = new Geom_BSplineCurve(u_poles, u_knots, u_mults, u_degree);
    profileCurves.push_back(profile_root);

    Handle(Geom_BSplineCurve) profile_mid = new Geom_BSplineCurve(u1_poles, u_knots, u_mults, u_degree);
    //Scale by (0.66,1.,0.66) Translate by (0.2,0.5,0.)
    for(int i= 1; i< profile_root->NbPoles() + 1;i++){
        double X = profile_mid->Poles().Value(i).Coord().X()*0.66+0.2;
        double Y = profile_mid->Poles().Value(i).Coord().Y()*1.+0.5;
        double Z = profile_mid->Poles().Value(i).Coord().Z()*0.66+0.;
        gp_Pnt transformed_pole(X,Y,Z);
        profile_mid->SetPole(i,transformed_pole);
    }

    profileCurves.push_back(profile_mid);

    Handle(Geom_BSplineCurve) profile_tip = new Geom_BSplineCurve(u2_poles, u_knots, u_mults, u_degree);
    //Scale by (0.2,1.,0.1) Translate by (1.,2.,0.)
    for(int i= 1; i< profile_root->NbPoles() + 1;i++){
        double X = profile_tip->Poles().Value(i).Coord().X()*0.2+1.;
        double Y = profile_tip->Poles().Value(i).Coord().Y()*1.+2.;
        double Z = profile_tip->Poles().Value(i).Coord().Z()*0.1+0.;
        gp_Pnt transformed_pole(X,Y,Z);
        profile_tip->SetPole(i,transformed_pole);
    }

    profileCurves.push_back(profile_tip);

    for(int i=0; i<profileCurves.size(); i++){
        BRepBuilderAPI_MakeEdge edge(profileCurves[i]);
        tigl::dumpShape(edge ,"ProfleCurves","curve",i);
    }

    // one value per segment, the ends of the surface are not rounded
    std::vector<double> ird = {0., 0.25};
    std::vector<double> ord = {0.25, 0.};

    tigl::CTiglRoundedSegmentSurface lofter(profileCurves, ird, ord);
    Handle(Geom_BSplineSurface) surface = lofter.Surface();
    ASSERT_FALSE(surface.IsNull());

    // the surface interpolates the first and last profile
    double u1, u2, v1, v2;
    surface->Bounds(u1, u2, v1, v2);
    for (double v : {0., 0.3, 0.7, 1.}) {
        double vv = v1 + v * (v2 - v1);
        EXPECT_LT(surface->Value(u1, vv).Distance(profileCurves.front()->Value(vv)), 1e-10);
        EXPECT_LT(surface->Value(u2, vv).Distance(profileCurves.back()->Value(vv)), 1e-10);
    }
}

TEST(TestCTiglRoundedSegmentSurface, invalidRoundingDistancesThrow)
{
    std::vector<Handle(Geom_Curve)> profileCurves;
    for (int i = 0; i < 4; ++i) {
        TColgp_Array1OfPnt poles(1, 4);
        poles.SetValue(1, gp_Pnt(i, 0., 0.));
        poles.SetValue(2, gp_Pnt(i, 1., 0.5));
        poles.SetValue(3, gp_Pnt(i, 2., -0.5));
        poles.SetValue(4, gp_Pnt(i, 3., 0.));
        TColStd_Array1OfReal knots(1, 2);
        knots.SetValue(1, 0.);
        knots.SetValue(2, 1.);
        TColStd_Array1OfInteger mults(1, 2);
        mults.SetValue(1, 4);
        mults.SetValue(2, 4);
        profileCurves.push_back(new Geom_BSplineCurve(poles, knots, mults, 3));
    }

    auto make = [&](std::vector<double> inner, std::vector<double> outer) {
        return tigl::CTiglRoundedSegmentSurface(profileCurves, inner, outer).Surface();
    };

    // valid, including inner + outer == 1 in the middle segment
    EXPECT_NO_THROW(make({0., 0.5, 0.3}, {0.3, 0.5, 0.}));

    // inner + outer > 1: the surface would fold back onto itself
    EXPECT_THROW(make({0., 0.6, 0.3}, {0.3, 0.6, 0.}), tigl::CTiglError);
    // distance out of [0, 1]
    EXPECT_THROW(make({0., 0.2, 0.3}, {1.3, 0.2, 0.}), tigl::CTiglError);
    EXPECT_THROW(make({0., -0.2, 0.3}, {0.3, 0.2, 0.}), tigl::CTiglError);
    // wrong number of distances
    EXPECT_THROW(make({0., 0.2, 0.3, 0.}, {0.3, 0.2, 0., 0.}), tigl::CTiglError);
    // ends of the surface must not be rounded
    EXPECT_THROW(make({0.1, 0.2, 0.3}, {0.3, 0.2, 0.}), tigl::CTiglError);
    EXPECT_THROW(make({0., 0.2, 0.3}, {0.3, 0.2, 0.1}), tigl::CTiglError);
    // inner sections must be rounded on both sides
    EXPECT_THROW(make({0., 0., 0.3}, {0.3, 0.2, 0.}), tigl::CTiglError);
}

TEST(TestCTiglRoundedSegmentSurface, openCpacsTwoRoundedSegments){

        const char* filename = "TestData/simpletest-roundedSegmentSurface.cpacs.xml";
        ReturnCode tixiRet;
        TiglReturnCode tiglRet;

        TixiDocumentHandle tiglHandle = -1;
        TiglCPACSConfigurationHandle tixiHandle = -1;


        tiglHandle = -1;
        tixiHandle = -1;

        tixiRet = tixiOpenDocument(filename, &tixiHandle);
        ASSERT_TRUE (tixiRet == SUCCESS);

        tiglRet = tiglOpenCPACSConfiguration(tixiHandle, "", &tiglHandle);
        ASSERT_TRUE(tiglRet == TIGL_SUCCESS);

        tigl::CCPACSConfigurationManager& manager = tigl::CCPACSConfigurationManager::GetInstance();
        tigl::CCPACSConfiguration& config         = manager.GetConfiguration(tiglHandle);
        auto wing = config.GetWing(1).GetLoftWithCutouts();
        ASSERT_TRUE(BRepCheck_Analyzer(wing).IsValid());
}


TEST(TestCTiglRoundedSegmentSurface, openCpacsThreeRoundedSegments){

    const char* filename = "TestData/simpletest-roundedSegmentSurface2.cpacs.xml";
    ReturnCode tixiRet;
    TiglReturnCode tiglRet;

    TixiDocumentHandle tiglHandle = -1;
    TiglCPACSConfigurationHandle tixiHandle = -1;


    tiglHandle = -1;
    tixiHandle = -1;

    tixiRet = tixiOpenDocument(filename, &tixiHandle);
    ASSERT_TRUE (tixiRet == SUCCESS);

    tiglRet = tiglOpenCPACSConfiguration(tixiHandle, "", &tiglHandle);
    ASSERT_TRUE(tiglRet == TIGL_SUCCESS);

    tigl::CCPACSConfigurationManager& manager = tigl::CCPACSConfigurationManager::GetInstance();
    tigl::CCPACSConfiguration& config         = manager.GetConfiguration(tiglHandle);
    auto wing = config.GetWing(1).GetLoftWithCutouts();
    ASSERT_TRUE(BRepCheck_Analyzer(wing).IsValid());
}


namespace
{

double Volume(const TopoDS_Shape& shape)
{
    GProp_GProps props;
    BRepGProp::VolumeProperties(shape, props);
    return props.Mass();
}

int CountFacesNamed(const PNamedShape& loft, const std::string& name)
{
    int count = 0;
    for (unsigned int iFace = 0; iFace < loft->GetFaceCount(); ++iFace) {
        count += loft->GetFaceTraits(iFace).Name() == name ? 1 : 0;
    }
    return count;
}

// opens a CPACS file, optionally modifies the document before the configuration is created
class RoundedSegmentsConfig
{
public:
    explicit RoundedSegmentsConfig(const char* filename, const std::function<void(TixiDocumentHandle)>& modify = {})
    {
        EXPECT_EQ(SUCCESS, tixiOpenDocument(filename, &tixiHandle));
        if (modify) {
            modify(tixiHandle);
        }
        EXPECT_EQ(TIGL_SUCCESS, tiglOpenCPACSConfiguration(tixiHandle, "", &tiglHandle));
    }

    ~RoundedSegmentsConfig()
    {
        tiglCloseCPACSConfiguration(tiglHandle);
        tixiCloseDocument(tixiHandle);
    }

    tigl::CCPACSConfiguration& Config()
    {
        return tigl::CCPACSConfigurationManager::GetInstance().GetConfiguration(tiglHandle);
    }

    TixiDocumentHandle tixiHandle = -1;
    TiglCPACSConfigurationHandle tiglHandle = -1;
};

const char* roundedFuselageFile = "TestData/simpletest-roundedFuselage.cpacs.xml";
const char* roundedFuselagePath = "/cpacs/vehicles/aircraft/model/fuselages/fuselage[1]";

} // namespace

TEST(TestCTiglRoundedSegmentSurface, roundedFuselage)
{
    RoundedSegmentsConfig rounded(roundedFuselageFile);
    RoundedSegmentsConfig notRounded(roundedFuselageFile, [](TixiDocumentHandle tixi) {
        ASSERT_EQ(SUCCESS, tixiAddTextAttribute(tixi, roundedFuselagePath, "roundedSegments", "false"));
    });

    ASSERT_TRUE(*rounded.Config().GetFuselage(1).GetRoundedSegments());
    ASSERT_FALSE(*notRounded.Config().GetFuselage(1).GetRoundedSegments());

    TopoDS_Shape roundedLoft = rounded.Config().GetFuselage(1).GetLoft()->Shape();
    TopoDS_Shape defaultLoft = notRounded.Config().GetFuselage(1).GetLoft()->Shape();
    ASSERT_TRUE(BRepCheck_Analyzer(roundedLoft).IsValid());
    ASSERT_TRUE(BRepCheck_Analyzer(defaultLoft).IsValid());

    // the rounding must actually change the geometry
    double roundedVolume = Volume(roundedLoft);
    double defaultVolume = Volume(defaultLoft);
    EXPECT_GT(roundedVolume, 0.);
    EXPECT_GT(std::fabs(roundedVolume - defaultVolume) / defaultVolume, 1e-3);
}

TEST(TestCTiglRoundedSegmentSurface, roundedFuselageFaceTraits)
{
    RoundedSegmentsConfig rounded(roundedFuselageFile);
    PNamedShape loft = rounded.Config().GetFuselage(1).GetLoft();

    std::vector<std::string> names;
    for (unsigned int iFace = 0; iFace < loft->GetFaceCount(); ++iFace) {
        names.push_back(loft->GetFaceTraits(iFace).Name());
        EXPECT_FALSE(names.back().empty()) << "face " << iFace;
    }
    EXPECT_NE(std::find(names.begin(), names.end(), "Front"), names.end());
    EXPECT_NE(std::find(names.begin(), names.end(), "Rear"), names.end());
    EXPECT_NE(std::find(names.begin(), names.end(), loft->Name()), names.end());
}

TEST(TestCTiglRoundedSegmentSurface, roundedFuselageMissingDistanceUsesDefault)
{
    const std::string distancePath = std::string(roundedFuselagePath) + "/segments/segment[2]/innerRoundingDistance";

    // the innerRoundingDistance of the second segment is missing -> the default is used
    RoundedSegmentsConfig missing(roundedFuselageFile, [&](TixiDocumentHandle tixi) {
        ASSERT_EQ(SUCCESS, tixiRemoveElement(tixi, distancePath.c_str()));
    });
    // the same distance, explicitly set to the default value
    RoundedSegmentsConfig explicitDefault(roundedFuselageFile, [&](TixiDocumentHandle tixi) {
        ASSERT_EQ(SUCCESS, tixiUpdateDoubleElement(tixi, distancePath.c_str(), tigl::defaultRoundingDistance, "%g"));
    });

    TopoDS_Shape missingLoft = missing.Config().GetFuselage(1).GetLoft()->Shape();
    TopoDS_Shape explicitLoft = explicitDefault.Config().GetFuselage(1).GetLoft()->Shape();
    ASSERT_TRUE(BRepCheck_Analyzer(missingLoft).IsValid());

    // both lofts must be identical
    EXPECT_NEAR(Volume(missingLoft), Volume(explicitLoft), 1e-9 * Volume(explicitLoft));
}

TEST(TestCTiglRoundedSegmentSurface, roundedFuselageAllDistancesMissing)
{
    // no rounding distances at all -> the default is used at all inner sections
    RoundedSegmentsConfig rounded(roundedFuselageFile, [](TixiDocumentHandle tixi) {
        const std::string segments = std::string(roundedFuselagePath) + "/segments";
        ASSERT_EQ(SUCCESS, tixiRemoveElement(tixi, (segments + "/segment[1]/outerRoundingDistance").c_str()));
        ASSERT_EQ(SUCCESS, tixiRemoveElement(tixi, (segments + "/segment[2]/innerRoundingDistance").c_str()));
    });

    TopoDS_Shape loft = rounded.Config().GetFuselage(1).GetLoft()->Shape();
    ASSERT_TRUE(BRepCheck_Analyzer(loft).IsValid());
    EXPECT_GT(Volume(loft), 0.);
}

TEST(TestCTiglRoundedSegmentSurface, roundedWingDefaultDistanceSumExceedsOneThrows)
{
    // the middle segment of this wing has an inner and an outer rounding distance
    const char* filename = "TestData/simpletest-roundedSegmentSurface2.cpacs.xml";
    const std::string segmentPath = "/cpacs/vehicles/aircraft/model/wings/wing[1]/segments/segment[2]";

    // a missing innerRoundingDistance defaults to 0.1, the given 0.95 -> sum 1.05 > 1
    RoundedSegmentsConfig rounded(filename, [&](TixiDocumentHandle tixi) {
        ASSERT_EQ(SUCCESS, tixiRemoveElement(tixi, (segmentPath + "/innerRoundingDistance").c_str()));
        ASSERT_EQ(SUCCESS, tixiUpdateDoubleElement(tixi, (segmentPath + "/outerRoundingDistance").c_str(), 0.95, "%g"));
    });
    try {
        rounded.Config().GetWing(1).GetLoft();
        FAIL() << "Expected a CTiglError, as the default and the given rounding distance sum up to more than 1";
    }
    catch (const tigl::CTiglError& err) {
        EXPECT_NE(std::string(err.what()).find("must not exceed 1"), std::string::npos) << err.what();
    }
}

TEST(TestCTiglRoundedSegmentSurface, roundedFuselageWithGuidesAndDifferentProfiles)
{
    // This fuselage uses guide curves and a different profile in every section.
    // If roundedSegments is set, the rounded algorithm must be used and the guides are ignored.
    const char* path = "/cpacs/vehicles/aircraft/model/fuselages/fuselage[1]";
    auto makeRounded = [path](TixiDocumentHandle tixi) {
        ASSERT_EQ(SUCCESS, tixiAddTextAttribute(tixi, path, "roundedSegments", "true"));
        ASSERT_EQ(SUCCESS, tixiAddDoubleElement(tixi, (std::string(path) + "/segments/segment[1]").c_str(),
                                                "outerRoundingDistance", 0.2, "%g"));
        ASSERT_EQ(SUCCESS, tixiAddDoubleElement(tixi, (std::string(path) + "/segments/segment[2]").c_str(),
                                                "innerRoundingDistance", 0.2, "%g"));
    };

    RoundedSegmentsConfig rounded("TestData/simple_test_guide_curves.xml", makeRounded);
    RoundedSegmentsConfig withGuides("TestData/simple_test_guide_curves.xml");

    TopoDS_Shape roundedLoft = rounded.Config().GetFuselage(1).GetLoft()->Shape();
    TopoDS_Shape guidesLoft  = withGuides.Config().GetFuselage(1).GetLoft()->Shape();
    ASSERT_TRUE(BRepCheck_Analyzer(roundedLoft).IsValid());
    ASSERT_TRUE(BRepCheck_Analyzer(guidesLoft).IsValid());
    EXPECT_GT(std::fabs(Volume(roundedLoft) - Volume(guidesLoft)) / Volume(guidesLoft), 1e-3);
}

TEST(TestCTiglRoundedSegmentSurface, makeLoftIgnoresGuidesIfRounded)
{
    // three non-rational profile curves of different size
    auto makeProfile = [](double x, double scale) {
        TColgp_Array1OfPnt poles(1, 7);
        poles.SetValue(1, gp_Pnt(x, 1.0 * scale, 0.));
        poles.SetValue(2, gp_Pnt(x, 0.66 * scale, -0.3 * scale));
        poles.SetValue(3, gp_Pnt(x, 0., -0.5 * scale));
        poles.SetValue(4, gp_Pnt(x, -0.5 * scale, 0.));
        poles.SetValue(5, gp_Pnt(x, 0., 0.5 * scale));
        poles.SetValue(6, gp_Pnt(x, 0.66 * scale, 0.3 * scale));
        poles.SetValue(7, gp_Pnt(x, 1.0 * scale, 0.));
        TColStd_Array1OfReal knots(1, 5);
        TColStd_Array1OfInteger mults(1, 5);
        for (int i = 1; i <= 5; ++i) {
            knots.SetValue(i, (i - 1) / 4.);
            mults.SetValue(i, (i == 1 || i == 5) ? 4 : 1);
        }
        Handle(Geom_BSplineCurve) curve = new Geom_BSplineCurve(poles, knots, mults, 3);
        return BRepBuilderAPI_MakeWire(BRepBuilderAPI_MakeEdge(curve).Edge()).Wire();
    };

    auto makeLofter = [&](CTiglMakeLoft& lofter) {
        lofter.addProfiles(makeProfile(0., 1.));
        lofter.addProfiles(makeProfile(1., 1.5));
        lofter.addProfiles(makeProfile(2., 1.));
        lofter.setRoundedSegments(true);
        lofter.setInnerRoundingDistance({0., 0.25});
        lofter.setOuterRoundingDistance({0.25, 0.});
    };

    CTiglMakeLoft roundedLofter;
    makeLofter(roundedLofter);

    CTiglMakeLoft roundedWithGuidesLofter;
    makeLofter(roundedWithGuidesLofter);
    roundedWithGuidesLofter.addGuides(
        BRepBuilderAPI_MakeWire(BRepBuilderAPI_MakeEdge(gp_Pnt(0., 1., 0.), gp_Pnt(2., 1., 0.)).Edge()).Wire());

    double expected = Volume(roundedLofter.Shape());
    EXPECT_GT(expected, 0.);
    EXPECT_NEAR(expected, Volume(roundedWithGuidesLofter.Shape()), 1e-10);
}

TEST(TestCTiglRoundedSegmentSurface, roundedDuct)
{
    const char* path = "/cpacs/vehicles/aircraft/model/ducts/duct[1]";
    auto makeRounded = [path](TixiDocumentHandle tixi) {
        ASSERT_EQ(SUCCESS, tixiAddTextAttribute(tixi, path, "roundedSegments", "true"));
        ASSERT_EQ(SUCCESS, tixiAddDoubleElement(tixi, (std::string(path) + "/segments/segment[1]").c_str(),
                                                "outerRoundingDistance", 0.25, "%g"));
        ASSERT_EQ(SUCCESS, tixiAddDoubleElement(tixi, (std::string(path) + "/segments/segment[2]").c_str(),
                                                "innerRoundingDistance", 0.25, "%g"));
    };
    RoundedSegmentsConfig rounded("TestData/simpletest_ducts.xml", makeRounded);

    const tigl::CCPACSDuct& duct = rounded.Config().GetDucts()->GetDuct("SimpleDuct");
    ASSERT_TRUE(*duct.GetRoundedSegments());
    PNamedShape loft = duct.GetLoft();
    ASSERT_TRUE(BRepCheck_Analyzer(loft->Shape()).IsValid());
    EXPECT_GT(Volume(loft->Shape()), 0.);
    for (unsigned int iFace = 0; iFace < loft->GetFaceCount(); ++iFace) {
        EXPECT_FALSE(loft->GetFaceTraits(iFace).Name().empty()) << "face " << iFace;
    }
}

TEST(TestCTiglRoundedSegmentSurface, roundedFuselageDistanceOutOfRangeThrows)
{
    // a rounding distance must be within [0, 1]
    for (double value : {1.2, -0.1}) {
        RoundedSegmentsConfig rounded(roundedFuselageFile, [value](TixiDocumentHandle tixi) {
            ASSERT_EQ(SUCCESS, tixiUpdateDoubleElement(tixi, (std::string(roundedFuselagePath) +
                                                              "/segments/segment[1]/outerRoundingDistance").c_str(), value, "%g"));
        });
        try {
            rounded.Config().GetFuselage(1).GetLoft();
            FAIL() << "Expected a CTiglError due to outerRoundingDistance = " << value;
        }
        catch (const tigl::CTiglError& err) {
            EXPECT_NE(std::string(err.what()).find("segmentD150_Fuselage_1Segment2ID"), std::string::npos) << err.what();
        }
    }
}

TEST(TestCTiglRoundedSegmentSurface, roundedWingDistanceSumExceedsOneThrows)
{
    // the middle segment of this wing has an inner and an outer rounding distance
    const char* filename = "TestData/simpletest-roundedSegmentSurface2.cpacs.xml";
    const std::string segmentPath = "/cpacs/vehicles/aircraft/model/wings/wing[1]/segments/segment[2]";

    std::string segmentUID;
    RoundedSegmentsConfig rounded(filename, [&](TixiDocumentHandle tixi) {
        char* uid = nullptr;
        ASSERT_EQ(SUCCESS, tixiGetTextAttribute(tixi, segmentPath.c_str(), "uID", &uid));
        segmentUID = uid;
        ASSERT_EQ(SUCCESS, tixiUpdateDoubleElement(tixi, (segmentPath + "/innerRoundingDistance").c_str(), 0.6, "%g"));
        ASSERT_EQ(SUCCESS, tixiUpdateDoubleElement(tixi, (segmentPath + "/outerRoundingDistance").c_str(), 0.6, "%g"));
    });
    try {
        rounded.Config().GetWing(1).GetLoft();
        FAIL() << "Expected a CTiglError, as the rounding distances of a segment sum up to more than 1";
    }
    catch (const tigl::CTiglError& err) {
        EXPECT_NE(std::string(err.what()).find(segmentUID), std::string::npos) << err.what();
        EXPECT_NE(std::string(err.what()).find("must not exceed 1"), std::string::npos) << err.what();
    }
}

TEST(TestCTiglRoundedSegmentSurface, roundingDistancesWithoutRoundedSegmentsWarn)
{
    // roundedSegments="false", but the segments still define rounding distances
    RoundedSegmentsConfig notRounded(roundedFuselageFile, [](TixiDocumentHandle tixi) {
        ASSERT_EQ(SUCCESS, tixiAddTextAttribute(tixi, roundedFuselagePath, "roundedSegments", "false"));
    });

    CaptureTiGLLog log{TILOG_WARNING};
    notRounded.Config().GetFuselage(1).GetLoft();
    std::string output = log.log();

    EXPECT_NE(output.find("roundedSegments"), std::string::npos) << output;
    EXPECT_NE(output.find("segmentD150_Fuselage_1Segment3ID"), std::string::npos) << output;
}

TEST(TestCTiglRoundedSegmentSurface, roundingDistancesWithoutRoundedSegmentsAttributeWarn)
{
    // the roundedSegments attribute is missing, but the segments define rounding distances
    const char* filename = "TestData/simpletest-roundedSegmentSurface2.cpacs.xml";
    RoundedSegmentsConfig notRounded(filename, [](TixiDocumentHandle tixi) {
        ASSERT_EQ(SUCCESS, tixiRemoveAttribute(tixi, "/cpacs/vehicles/aircraft/model/wings/wing[1]", "roundedSegments"));
    });
    ASSERT_FALSE(notRounded.Config().GetWing(1).GetRoundedSegments().get_value_or(false));

    CaptureTiGLLog log{TILOG_WARNING};
    notRounded.Config().GetWing(1).GetLoft();
    std::string output = log.log();

    EXPECT_NE(output.find("roundedSegments"), std::string::npos) << output;
    EXPECT_NE(output.find(notRounded.Config().GetWing(1).GetSegment(2).GetUID()), std::string::npos) << output;
}

TEST(TestCTiglRoundedSegmentSurface, roundedSegmentsDoNotWarnAboutDistances)
{
    RoundedSegmentsConfig rounded(roundedFuselageFile);

    CaptureTiGLLog log{TILOG_WARNING};
    rounded.Config().GetFuselage(1).GetLoft();
    std::string output = log.log();

    EXPECT_EQ(output.find("is not set to true"), std::string::npos) << output;
}

namespace
{

const char* roundedWingFile = "TestData/simpletest-roundedSegmentSurface2.cpacs.xml";
const char* roundedWingSegmentsPath = "/cpacs/vehicles/aircraft/model/wings/wing[1]/segments";

double Distance(const TopoDS_Shape& s1, const TopoDS_Shape& s2)
{
    BRepExtrema_DistShapeShape dist(s1, s2);
    return dist.Value();
}

} // namespace

TEST(TestCTiglRoundedSegmentSurface, roundedWingZeroDistanceCreatesKink)
{
    // the wing has 3 segments, the outerRoundingDistance of the middle segment is set to zero
    // -> the section between segment 2 and 3 forms a kink, the innerRoundingDistance of segment 3 is ignored
    RoundedSegmentsConfig rounded(roundedWingFile);
    RoundedSegmentsConfig kinked(roundedWingFile, [](TixiDocumentHandle tixi) {
        ASSERT_EQ(SUCCESS, tixiUpdateDoubleElement(tixi, (std::string(roundedWingSegmentsPath) +
                                                          "/segment[2]/outerRoundingDistance").c_str(), 0., "%g"));
    });

    auto& wing = kinked.Config().GetWing(1);
    ASSERT_EQ(3, wing.GetSegmentCount());
    EXPECT_EQ(2, tigl::CountRoundedLoftParts(wing.GetSegments()));

    PNamedShape roundedLoft = rounded.Config().GetWing(1).GetLoft();
    PNamedShape kinkedLoft = wing.GetLoft();
    ASSERT_TRUE(BRepCheck_Analyzer(kinkedLoft->Shape()).IsValid());
    EXPECT_GT(Volume(kinkedLoft->Shape()), 0.);

    // the loft is split into two parts at the kink, hence twice the number of faces (except the two caps)
    EXPECT_EQ(2 * (roundedLoft->GetFaceCount() - 2), kinkedLoft->GetFaceCount() - 2);

    // the loft passes exactly through the profile at the kink, whereas the rounded loft does not
    TopoDS_Wire kinkProfile = wing.GetSegment(2).GetOuterWire();
    EXPECT_LT(Distance(kinkedLoft->Shape(), kinkProfile), 1e-6);
    EXPECT_GT(Distance(roundedLoft->Shape(), kinkProfile), 1e-4);

    // all faces are named
    for (unsigned int iFace = 0; iFace < kinkedLoft->GetFaceCount(); ++iFace) {
        EXPECT_FALSE(kinkedLoft->GetFaceTraits(iFace).Name().empty()) << "face " << iFace;
    }
}

TEST(TestCTiglRoundedSegmentSurface, roundedWingAllZeroDistancesEqualsLinearLoft)
{
    // all inner sections form kinks -> each segment is a straight connection of its profiles,
    // which is the same as the default (linear) loft
    RoundedSegmentsConfig kinked(roundedWingFile, [](TixiDocumentHandle tixi) {
        const std::string segments = roundedWingSegmentsPath;
        ASSERT_EQ(SUCCESS, tixiUpdateDoubleElement(tixi, (segments + "/segment[1]/outerRoundingDistance").c_str(), 0., "%g"));
        ASSERT_EQ(SUCCESS, tixiUpdateDoubleElement(tixi, (segments + "/segment[2]/innerRoundingDistance").c_str(), 0., "%g"));
        ASSERT_EQ(SUCCESS, tixiUpdateDoubleElement(tixi, (segments + "/segment[2]/outerRoundingDistance").c_str(), 0., "%g"));
        ASSERT_EQ(SUCCESS, tixiUpdateDoubleElement(tixi, (segments + "/segment[3]/innerRoundingDistance").c_str(), 0., "%g"));
    });
    RoundedSegmentsConfig linear(roundedWingFile, [](TixiDocumentHandle tixi) {
        ASSERT_EQ(SUCCESS, tixiAddTextAttribute(tixi, "/cpacs/vehicles/aircraft/model/wings/wing[1]", "roundedSegments", "false"));
    });

    EXPECT_EQ(3, tigl::CountRoundedLoftParts(kinked.Config().GetWing(1).GetSegments()));

    TopoDS_Shape kinkedLoft = kinked.Config().GetWing(1).GetLoft()->Shape();
    TopoDS_Shape linearLoft = linear.Config().GetWing(1).GetLoft()->Shape();
    ASSERT_TRUE(BRepCheck_Analyzer(kinkedLoft).IsValid());
    EXPECT_NEAR(Volume(linearLoft), Volume(kinkedLoft), 1e-6 * Volume(linearLoft));
}

TEST(TestCTiglRoundedSegmentSurface, roundedFuselageZeroDistanceFaceTraits)
{
    // the fuselage has 2 segments, a zero distance at the inner section splits the loft into 2 parts
    RoundedSegmentsConfig kinked(roundedFuselageFile, [](TixiDocumentHandle tixi) {
        ASSERT_EQ(SUCCESS, tixiUpdateDoubleElement(tixi, (std::string(roundedFuselagePath) +
                                                          "/segments/segment[2]/innerRoundingDistance").c_str(), 0., "%g"));
    });
    RoundedSegmentsConfig rounded(roundedFuselageFile);

    auto& fuselage = kinked.Config().GetFuselage(1);
    EXPECT_EQ(2, tigl::CountRoundedLoftParts(fuselage.GetSegments()));

    PNamedShape kinkedLoft = fuselage.GetLoft();
    PNamedShape roundedLoft = rounded.Config().GetFuselage(1).GetLoft();
    ASSERT_TRUE(BRepCheck_Analyzer(kinkedLoft->Shape()).IsValid());

    // the face names are the same as for the rounded loft, but for both parts
    EXPECT_EQ(2 * CountFacesNamed(roundedLoft, roundedLoft->Name()), CountFacesNamed(kinkedLoft, kinkedLoft->Name()));
    EXPECT_EQ(2 * CountFacesNamed(roundedLoft, "symmetry"), CountFacesNamed(kinkedLoft, "symmetry"));
    EXPECT_EQ(1, CountFacesNamed(kinkedLoft, "Front"));
    EXPECT_EQ(1, CountFacesNamed(kinkedLoft, "Rear"));
}

TEST(TestCTiglRoundedSegmentSurface, kinkWithGivenNonZeroDistanceWarns)
{
    // innerRoundingDistance = 0 at the inner section, the outerRoundingDistance (0.25) on the other side is given
    RoundedSegmentsConfig kinked(roundedFuselageFile, [](TixiDocumentHandle tixi) {
        ASSERT_EQ(SUCCESS, tixiUpdateDoubleElement(tixi, (std::string(roundedFuselagePath) +
                                                          "/segments/segment[2]/innerRoundingDistance").c_str(), 0., "%g"));
    });

    CaptureTiGLLog log{TILOG_WARNING};
    kinked.Config().GetFuselage(1).GetLoft();
    std::string output = log.log();

    EXPECT_NE(output.find("forms a kink"), std::string::npos) << output;
    EXPECT_NE(output.find("segmentD150_Fuselage_1Segment2ID"), std::string::npos) << output;
}

TEST(TestCTiglRoundedSegmentSurface, kinkWithMissingDistanceDoesNotWarn)
{
    // innerRoundingDistance = 0 at the inner section, the outerRoundingDistance on the other side is missing
    RoundedSegmentsConfig kinked(roundedFuselageFile, [](TixiDocumentHandle tixi) {
        const std::string segments = std::string(roundedFuselagePath) + "/segments";
        ASSERT_EQ(SUCCESS, tixiRemoveElement(tixi, (segments + "/segment[1]/outerRoundingDistance").c_str()));
        ASSERT_EQ(SUCCESS, tixiUpdateDoubleElement(tixi, (segments + "/segment[2]/innerRoundingDistance").c_str(), 0., "%g"));
    });

    CaptureTiGLLog log{TILOG_WARNING};
    kinked.Config().GetFuselage(1).GetLoft();
    std::string output = log.log();

    EXPECT_EQ(output.find("forms a kink"), std::string::npos) << output;
}

namespace
{

const char* guideCurvesFile = "TestData/simple_test_guide_curves.xml";
const char* guideCurvesWingPath = "/cpacs/vehicles/aircraft/model/wings/wing[1]";

void EnableRoundedSegments(TixiDocumentHandle tixi)
{
    ASSERT_EQ(SUCCESS, tixiAddTextAttribute(tixi, guideCurvesWingPath, "roundedSegments", "true"));
}

} // namespace

TEST(TestCTiglRoundedSegmentSurface, roundedWingWithGuideCurvesFaceTraits)
{
    // the guide curves are ignored by the rounded segments algorithm, the faces must still be named
    RoundedSegmentsConfig rounded(guideCurvesFile, EnableRoundedSegments);
    ASSERT_TRUE(rounded.Config().GetWing(1).GetRoundedSegments().get_value_or(false));

    CaptureTiGLLog log{TILOG_WARNING};
    PNamedShape loft = rounded.Config().GetWing(1).GetLoft();
    std::string output = log.log();

    EXPECT_EQ(output.find("Unable to determine wing face names"), std::string::npos) << output;
    ASSERT_TRUE(BRepCheck_Analyzer(loft->Shape()).IsValid());
    for (unsigned int iFace = 0; iFace < loft->GetFaceCount(); ++iFace) {
        EXPECT_FALSE(loft->GetFaceTraits(iFace).Name().empty()) << "face " << iFace;
    }
    // the profiles are split at the leading edge -> separate upper and lower faces
    EXPECT_GT(CountFacesNamed(loft, "Top"), 0);
    EXPECT_EQ(CountFacesNamed(loft, "Top"), CountFacesNamed(loft, "Bottom"));
    EXPECT_EQ(1, CountFacesNamed(loft, "Inside"));
    EXPECT_EQ(1, CountFacesNamed(loft, "Outside"));
}

TEST(TestCTiglRoundedSegmentSurface, roundedWingIgnoresGuideCurves)
{
    // the rounded loft of a wing with guide curves equals the rounded loft of the same wing without them
    RoundedSegmentsConfig withGuides(guideCurvesFile, EnableRoundedSegments);
    RoundedSegmentsConfig withoutGuides(guideCurvesFile, [](TixiDocumentHandle tixi) {
        EnableRoundedSegments(tixi);
        for (int iSegment = 1; iSegment <= 3; ++iSegment) {
            const std::string path = std::string(guideCurvesWingPath) + "/segments/segment[" + std::to_string(iSegment) + "]/guideCurves";
            ASSERT_EQ(SUCCESS, tixiRemoveElement(tixi, path.c_str()));
        }
    });

    PNamedShape loftWithGuides = withGuides.Config().GetWing(1).GetLoft();
    PNamedShape loftWithoutGuides = withoutGuides.Config().GetWing(1).GetLoft();

    EXPECT_EQ(loftWithoutGuides->GetFaceCount(), loftWithGuides->GetFaceCount());
    EXPECT_NEAR(Volume(loftWithoutGuides->Shape()), Volume(loftWithGuides->Shape()),
                1e-9 * Volume(loftWithoutGuides->Shape()));
}
