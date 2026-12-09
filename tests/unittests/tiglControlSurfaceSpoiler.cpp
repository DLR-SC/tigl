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

/**
 * Tests for spoilers (wing/componentSegment/controlSurfaces/spoilers/spoiler).
 *
 * The geometry is checked by measuring: line intersections in the border planes,
 * volumes and boolean overlaps.
 */

#include "test.h"
#include "tigl.h"

#include "CCPACSConfigurationManager.h"
#include "CCPACSConfiguration.h"
#include "CCPACSWing.h"
#include "CCPACSWingComponentSegment.h"
#include "CCPACSControlSurfaces.h"
#include "CCPACSSpoiler.h"
#include "CCPACSControlSurfaceOuterShapeSpoiler.h"
#include "CCPACSControlSurfaceBorderSpoiler.h"
#include "CTiglControlSurfaceBorderCoordinateSystem.h"
#include "CNamedShape.h"

#include <BRepAlgoAPI_Common.hxx>
#include <BRepBndLib.hxx>
#include <BRepCheck_Analyzer.hxx>
#include <BRepGProp.hxx>
#include <BRepIntCurveSurface_Inter.hxx>
#include <Bnd_Box.hxx>
#include <GProp_GProps.hxx>
#include <TopExp_Explorer.hxx>
#include <gp_Lin.hxx>

#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

namespace
{

const char* kFile           = "TestData/CPACS_30_aircraft_flaps.xml";
const char* kConfig         = "D150_VAMP";
const char* kCompSeg        = "D150_VAMP_W1_CompSeg1";
const std::string kSpoiler4 = "D150_VAMP_W1_CompSeg1_Spoiler4";
const std::string kSpoiler4Xp =
    "/cpacs/vehicles/aircraft/model/wings/wing[1]/componentSegments/componentSegment[1]"
    "/controlSurfaces/spoilers/spoiler[1]";
const std::vector<std::string> kSpoilers = {
    "D150_VAMP_W1_CompSeg1_Spoiler4", "D150_VAMP_W1_CompSeg1_Spoiler5", "D150_VAMP_W1_CompSeg1_Spoiler6",
    "D150_VAMP_W1_CompSeg1_Spoiler7", "D150_VAMP_W1_CompSeg1_Spoiler8"};

double Volume(const TopoDS_Shape& shape)
{
    GProp_GProps props;
    BRepGProp::VolumeProperties(shape, props);
    return props.Mass();
}

int SolidCount(const TopoDS_Shape& shape)
{
    int n = 0;
    for (TopExp_Explorer exp(shape, TopAbs_SOLID); exp.More(); exp.Next()) {
        ++n;
    }
    return n;
}

double CommonVolume(const TopoDS_Shape& a, const TopoDS_Shape& b)
{
    BRepAlgoAPI_Common common(a, b);
    EXPECT_TRUE(common.IsDone());
    return Volume(common.Shape());
}

/// Heights (along ydir) where the line through p in direction ydir pierces the boundary of
/// shape, sorted ascending
std::vector<double> PierceHeights(const TopoDS_Shape& shape, const gp_Pnt& p, const gp_Vec& ydir)
{
    std::vector<double> heights;
    gp_Dir dir(ydir);
    BRepIntCurveSurface_Inter inter;
    for (inter.Init(shape, gp_Lin(p, dir), 1e-7); inter.More(); inter.Next()) {
        heights.push_back(gp_Vec(p, inter.Pnt()).Dot(gp_Vec(dir)));
    }
    std::sort(heights.begin(), heights.end());
    // a line through a shared edge reports the point once per face
    heights.erase(std::unique(heights.begin(), heights.end(),
                              [](double a, double b) {
                                  return std::abs(a - b) < 1e-7;
                              }),
                  heights.end());
    return heights;
}

/**
 * Probes the cross-section of a shape in the plane of a border.
 *
 * x is the local chord position along the border: 0 at (etaLE, xsiLE), 1 at (etaTE, xsiTE).
 * The plane is moved slightly into the spoiler, so that the probe lines do not run inside
 * the planar end face of the spoiler.
 */
struct BorderProbe {
    BorderProbe(const tigl::CTiglControlSurfaceBorderCoordinateSystem& c, const gp_Vec& towardsInside)
        : coords(c)
    {
        gp_Vec n = coords.getNormal();
        if (n.Dot(towardsInside) < 0.) {
            n.Reverse();
        }
        shift = n * 1e-4;
    }

    std::vector<double> Heights(const TopoDS_Shape& shape, double x) const
    {
        gp_Pnt p = coords.getLe().Translated(gp_Vec(coords.getLe(), coords.getTe()) * x + shift);
        return PierceHeights(shape, p, coords.getYDir());
    }

    tigl::CTiglControlSurfaceBorderCoordinateSystem coords;
    gp_Vec shift;
};

/// Probes for the inner and outer border of a spoiler
std::vector<BorderProbe> BorderProbes(const tigl::CCPACSSpoiler& spoiler)
{
    gp_Vec upDir  = spoiler.GetNormalOfControlSurfaceDevice();
    auto inner    = spoiler.GetOuterShape().GetInnerBorder().GetCoordinateSystem(upDir);
    auto outer    = spoiler.GetOuterShape().GetOuterBorder().GetCoordinateSystem(upDir);
    gp_Vec in2out = gp_Vec(inner.getLe(), outer.getLe());
    return {BorderProbe(inner, in2out), BorderProbe(outer, -in2out)};
}

/**
 * Checks the wedge of a spoiler in the plane of one border:
 *  - nothing in front of xsiLE or behind xsiTE,
 *  - the upper side is the upper skin of the wing,
 *  - the front face drops to relHeightLE of the local airfoil height,
 *  - the lower side is straight from there to the upper skin at xsiTE.
 */
void CheckWedge(const BorderProbe& probe, const TopoDS_Shape& spoiler, const TopoDS_Shape& wing, double relHeightLE)
{
    const double tol = 1e-4; // m, local airfoil height is about 0.3 m

    EXPECT_TRUE(probe.Heights(spoiler, -0.01).empty()) << "spoiler reaches in front of xsiLE";
    EXPECT_TRUE(probe.Heights(spoiler, 1.01).empty()) << "spoiler reaches behind xsiTE";

    auto wingLE = probe.Heights(wing, 0.);
    auto wingTE = probe.Heights(wing, 1.);
    ASSERT_EQ(2u, wingLE.size());
    ASSERT_EQ(2u, wingTE.size());
    const double lowLE = wingLE[0] + relHeightLE * (wingLE[1] - wingLE[0]);
    const double topTE = wingTE[1];

    for (double x : {0.001, 0.1, 0.5, 0.9}) {
        auto w = probe.Heights(wing, x);
        auto s = probe.Heights(spoiler, x);
        ASSERT_EQ(2u, w.size()) << "x = " << x;
        ASSERT_EQ(2u, s.size()) << "x = " << x;
        EXPECT_NEAR(w[1], s[1], tol) << "upper side is not the upper skin at x = " << x;
        EXPECT_NEAR(lowLE + x * (topTE - lowLE), s[0], tol) << "lower side is not straight at x = " << x;
    }

    // the wedge closes at the upper skin at xsiTE
    auto s = probe.Heights(spoiler, 0.99);
    ASSERT_EQ(2u, s.size());
    EXPECT_LT(s[1] - s[0], 0.02 * (wingLE[1] - wingLE[0]));
}

/// Opens kFile, applies a modification to the tixi document, and opens the configuration
class ModifiedConfiguration
{
public:
    explicit ModifiedConfiguration(const std::function<void(TixiDocumentHandle)>& modify)
    {
        EXPECT_EQ(SUCCESS, tixiOpenDocument(kFile, &m_tixi));
        modify(m_tixi);
        EXPECT_EQ(TIGL_SUCCESS, tiglOpenCPACSConfiguration(m_tixi, kConfig, &m_tigl));
    }

    ~ModifiedConfiguration()
    {
        tiglCloseCPACSConfiguration(m_tigl);
        tixiCloseDocument(m_tixi);
    }

    tigl::CCPACSSpoiler& Spoiler(const std::string& uid) const
    {
        return tigl::CCPACSConfigurationManager::GetInstance()
            .GetConfiguration(m_tigl)
            .GetUIDManager()
            .ResolveObject<tigl::CCPACSSpoiler>(uid);
    }

private:
    TixiDocumentHandle m_tixi           = -1;
    TiglCPACSConfigurationHandle m_tigl = -1;
};

const tigl::CCPACSWing& WingOf(const tigl::CCPACSSpoiler& spoiler)
{
    return *tigl::ComponentSegment(spoiler).GetParent()->GetParent();
}

void AddToBothBorders(TixiDocumentHandle tixi, const std::function<void(const std::string&)>& add)
{
    ASSERT_EQ(SUCCESS, tixiCheckElement(tixi, kSpoiler4Xp.c_str()));
    char* uid = nullptr;
    ASSERT_EQ(SUCCESS, tixiGetTextAttribute(tixi, kSpoiler4Xp.c_str(), "uID", &uid));
    ASSERT_EQ(kSpoiler4, uid);
    add(kSpoiler4Xp + "/outerShape/innerBorder");
    add(kSpoiler4Xp + "/outerShape/outerBorder");
}

} // namespace

class TiglControlSurfaceSpoiler : public ::testing::Test
{
protected:
    static void SetUpTestCase()
    {
        ASSERT_EQ(SUCCESS, tixiOpenDocument(kFile, &tixiHandle));
        ASSERT_EQ(TIGL_SUCCESS, tiglOpenCPACSConfiguration(tixiHandle, kConfig, &tiglHandle));
    }

    static void TearDownTestCase()
    {
        ASSERT_EQ(TIGL_SUCCESS, tiglCloseCPACSConfiguration(tiglHandle));
        ASSERT_EQ(SUCCESS, tixiCloseDocument(tixiHandle));
        tiglHandle = -1;
        tixiHandle = -1;
    }

    static tigl::CCPACSSpoiler& Spoiler(const std::string& uid)
    {
        return tigl::CCPACSConfigurationManager::GetInstance()
            .GetConfiguration(tiglHandle)
            .GetUIDManager()
            .ResolveObject<tigl::CCPACSSpoiler>(uid);
    }

    static TixiDocumentHandle tixiHandle;
    static TiglCPACSConfigurationHandle tiglHandle;
};

TixiDocumentHandle TiglControlSurfaceSpoiler::tixiHandle           = -1;
TiglCPACSConfigurationHandle TiglControlSurfaceSpoiler::tiglHandle = -1;

TEST_F(TiglControlSurfaceSpoiler, tiglGetControlSurfaceCount)
{
    // 3 trailing edge devices, 3 leading edge devices, 5 spoilers
    int count = 0;
    ASSERT_EQ(TIGL_SUCCESS, tiglGetControlSurfaceCount(tiglHandle, kCompSeg, &count));
    EXPECT_EQ(11, count);
}

TEST_F(TiglControlSurfaceSpoiler, tiglGetSpoilerUID)
{
    char* uid = nullptr;
    EXPECT_EQ(TIGL_NULL_POINTER, tiglGetSpoilerUID(tiglHandle, kCompSeg, 1, nullptr));
    EXPECT_EQ(TIGL_NULL_POINTER, tiglGetSpoilerUID(tiglHandle, nullptr, 1, &uid));
    EXPECT_EQ(TIGL_UID_ERROR, tiglGetSpoilerUID(tiglHandle, "rmplstlzchn", 1, &uid));
    EXPECT_EQ(TIGL_NOT_FOUND, tiglGetSpoilerUID(-1, kCompSeg, 1, &uid));
    EXPECT_EQ(TIGL_INDEX_ERROR, tiglGetSpoilerUID(tiglHandle, kCompSeg, 0, &uid));
    EXPECT_EQ(TIGL_INDEX_ERROR, tiglGetSpoilerUID(tiglHandle, kCompSeg, 6, &uid));

    // component segment with control surfaces, but without spoilers
    EXPECT_EQ(TIGL_INDEX_ERROR, tiglGetSpoilerUID(tiglHandle, "D150_VAMP_HL1_CompSeg1", 1, &uid));

    for (int i = 1; i <= 5; ++i) {
        ASSERT_EQ(TIGL_SUCCESS, tiglGetSpoilerUID(tiglHandle, kCompSeg, i, &uid));
        EXPECT_EQ(kSpoilers[i - 1], uid);
    }
}

TEST_F(TiglControlSurfaceSpoiler, tiglGetControlSurfaceType)
{
    TiglControlSurfaceType type;
    for (const auto& uid : kSpoilers) {
        ASSERT_EQ(TIGL_SUCCESS, tiglGetControlSurfaceType(tiglHandle, uid.c_str(), &type));
        EXPECT_EQ(SPOILER, type);
    }
}

TEST_F(TiglControlSurfaceSpoiler, controlParameterApi)
{
    double value = -1.;
    ASSERT_EQ(TIGL_SUCCESS, tiglControlSurfaceGetMinimumControlParameter(tiglHandle, kSpoiler4.c_str(), &value));
    EXPECT_DOUBLE_EQ(0., value);
    ASSERT_EQ(TIGL_SUCCESS, tiglControlSurfaceGetMaximumControlParameter(tiglHandle, kSpoiler4.c_str(), &value));
    EXPECT_DOUBLE_EQ(1., value);

    ASSERT_EQ(TIGL_SUCCESS, tiglControlSurfaceSetControlParameter(tiglHandle, kSpoiler4.c_str(), 0.5));
    ASSERT_EQ(TIGL_SUCCESS, tiglControlSurfaceGetControlParameter(tiglHandle, kSpoiler4.c_str(), &value));
    EXPECT_DOUBLE_EQ(0.5, value);

    // clamped to the maximum
    ASSERT_EQ(TIGL_SUCCESS, tiglControlSurfaceSetControlParameter(tiglHandle, kSpoiler4.c_str(), 3.));
    ASSERT_EQ(TIGL_SUCCESS, tiglControlSurfaceGetControlParameter(tiglHandle, kSpoiler4.c_str(), &value));
    EXPECT_DOUBLE_EQ(1., value);

    ASSERT_EQ(TIGL_SUCCESS, tiglControlSurfaceSetControlParameter(tiglHandle, kSpoiler4.c_str(), 0.));
}

TEST_F(TiglControlSurfaceSpoiler, shapesAreValidSolids)
{
    for (const auto& uid : kSpoilers) {
        TopoDS_Shape shape = Spoiler(uid).GetFlapShape()->Shape();
        EXPECT_TRUE(BRepCheck_Analyzer(shape).IsValid()) << uid;
        EXPECT_EQ(1, SolidCount(shape)) << uid;
        EXPECT_GT(Volume(shape), 0.01) << uid;
    }
}

TEST_F(TiglControlSurfaceSpoiler, wedgeGeometryDefaultRelHeight)
{
    for (const auto& uid : kSpoilers) {
        SCOPED_TRACE(uid);
        const auto& spoiler = Spoiler(uid);
        EXPECT_FALSE(spoiler.GetOuterShape().GetInnerBorder().GetRelHeightLE_choice1());
        EXPECT_DOUBLE_EQ(tigl::CCPACSControlSurfaceBorderSpoiler::DefaultRelHeightLE,
                         spoiler.GetOuterShape().GetInnerBorder().GetRelHeightLEOrDefault());

        TopoDS_Shape shape = spoiler.GetFlapShape()->Shape();
        TopoDS_Shape wing  = WingOf(spoiler).GetWingCleanShape()->Shape();
        for (const auto& probe : BorderProbes(spoiler)) {
            CheckWedge(probe, shape, wing, 0.5);
        }
    }
}

TEST(TiglControlSurfaceSpoilerModified, wedgeGeometryExplicitRelHeight)
{
    for (double relHeight : {0., 0.3, 0.8}) {
        SCOPED_TRACE(relHeight);
        ModifiedConfiguration config([relHeight](TixiDocumentHandle tixi) {
            AddToBothBorders(tixi, [&](const std::string& border) {
                ASSERT_EQ(SUCCESS, tixiAddDoubleElement(tixi, border.c_str(), "relHeightLE", relHeight, "%g"));
            });
        });

        const auto& spoiler = config.Spoiler(kSpoiler4);
        EXPECT_DOUBLE_EQ(relHeight, spoiler.GetOuterShape().GetInnerBorder().GetRelHeightLEOrDefault());

        TopoDS_Shape shape = spoiler.GetFlapShape()->Shape();
        EXPECT_TRUE(BRepCheck_Analyzer(shape).IsValid());
        EXPECT_EQ(1, SolidCount(shape));
        TopoDS_Shape wing = WingOf(spoiler).GetWingCleanShape()->Shape();
        for (const auto& probe : BorderProbes(spoiler)) {
            CheckWedge(probe, shape, wing, relHeight);
        }
    }
}

TEST_F(TiglControlSurfaceSpoiler, volumeOfSpoilerAndCutout)
{
    for (const auto& uid : kSpoilers) {
        const auto& spoiler = Spoiler(uid);
        TopoDS_Shape shape  = spoiler.GetFlapShape()->Shape();
        TopoDS_Shape cutout = spoiler.GetCutOutShape()->Shape();
        TopoDS_Shape wing   = WingOf(spoiler).GetWingCleanShape()->Shape();

        const double volume = Volume(shape);
        EXPECT_NEAR(volume, CommonVolume(shape, wing), 1e-4 * volume) << uid;
        EXPECT_NEAR(volume, CommonVolume(cutout, wing), 1e-4 * volume) << uid;
    }
}

TEST_F(TiglControlSurfaceSpoiler, deflection)
{
    auto& spoiler      = Spoiler(kSpoiler4);
    const gp_Pnt inner = spoiler.GetInnerHingePoint();
    const gp_Pnt outer = spoiler.GetOuterHingePoint();

    // the trailing edge of the spoiler at the inner border
    const auto probe   = BorderProbes(spoiler)[0];
    const gp_Pnt te    = probe.coords.getTe().Translated(probe.coords.getYDir() *
                                                         probe.Heights(WingOf(spoiler).GetWingCleanShape()->Shape(), 1.)[1]);

    spoiler.SetControlParameter(1.);
    const gp_Trsf trsf = spoiler.GetFlapTransform();

    // the hinge points stay fixed
    EXPECT_LT(inner.Transformed(trsf).Distance(inner), 1e-8);
    EXPECT_LT(outer.Transformed(trsf).Distance(outer), 1e-8);

    // the trailing edge moves up by 50 degrees about the hinge axis
    const gp_Pnt teMoved = te.Transformed(trsf);
    EXPECT_GT(teMoved.Z() - te.Z(), 0.3);
    const gp_Vec axis(inner, outer);
    const gp_Vec before = gp_Vec(inner, te) - axis.Normalized() * gp_Vec(inner, te).Dot(axis.Normalized());
    const gp_Vec after  = gp_Vec(inner, teMoved) - axis.Normalized() * gp_Vec(inner, teMoved).Dot(axis.Normalized());
    EXPECT_NEAR(50., before.Angle(after) * 180. / M_PI, 1e-6);

    // the deflected shape reaches higher than the undeflected one
    // (AddOptimal: BRepBndLib::Add would bound the untrimmed skin surfaces)
    Bnd_Box boxBefore, boxAfter;
    BRepBndLib::AddOptimal(spoiler.GetFlapShape()->Shape(), boxBefore, false, false);
    BRepBndLib::AddOptimal(spoiler.GetTransformedFlapShape()->Shape(), boxAfter, false, false);
    EXPECT_GT(boxAfter.CornerMax().Z() - boxBefore.CornerMax().Z(), 0.3);

    spoiler.SetControlParameter(0.);
}

TEST_F(TiglControlSurfaceSpoiler, wingWithSpoilers)
{
    auto& spoiler = Spoiler(kSpoiler4);
    spoiler.SetControlParameter(1.);
    auto& wing = const_cast<tigl::CCPACSWing&>(WingOf(spoiler));

    PNamedShape loft;
    ASSERT_NO_THROW(loft = wing.GetLoft());
    ASSERT_TRUE(loft);
    EXPECT_GT(Volume(loft->Shape()), 0.);

    // the undeflected spoiler is cut out of the wing
    TopoDS_Shape shape   = spoiler.GetFlapShape()->Shape();
    TopoDS_Shape withCut = wing.GetLoftWithCutouts();
    EXPECT_LT(CommonVolume(withCut, shape), 1e-4 * Volume(shape));

    spoiler.SetControlParameter(0.);
}

TEST(TiglControlSurfaceSpoilerModified, invalidSpoilerDoesNotBreakWing)
{
    // relHeightLE outside [0, 1) makes the spoiler border throw
    ModifiedConfiguration config([](TixiDocumentHandle tixi) {
        AddToBothBorders(tixi, [&](const std::string& border) {
            ASSERT_EQ(SUCCESS, tixiAddDoubleElement(tixi, border.c_str(), "relHeightLE", 1.5, "%g"));
        });
    });

    auto& spoiler = config.Spoiler(kSpoiler4);
    EXPECT_THROW(spoiler.GetFlapShape(), tigl::CTiglError);

    // the invalid spoiler is skipped, the wing with cutouts and flaps can still be built
    auto& wing = const_cast<tigl::CCPACSWing&>(WingOf(spoiler));
    EXPECT_NO_THROW(wing.GetLoftWithCutouts());

    wing.SetBuildFlaps(true);
    PNamedShape loft;
    EXPECT_NO_THROW(loft = wing.GetLoft());
    wing.SetBuildFlaps(false);
    ASSERT_TRUE(loft);
    EXPECT_GT(Volume(loft->Shape()), 0.);
}

TEST(TiglControlSurfaceSpoilerModified, spoilerEndingAtWingTrailingEdge)
{
    // The skin points at the spoiler trailing edge are computed exactly at the wing trailing edge.
    // Check this for the sharp trailing edge of the test wing and for a blunt one.
    for (bool bluntTE : {false, true}) {
        SCOPED_TRACE(bluntTE ? "blunt trailing edge" : "sharp trailing edge");
        ModifiedConfiguration config([bluntTE](TixiDocumentHandle tixi) {
            AddToBothBorders(tixi, [&](const std::string& border) {
                std::string xsiTE = border + "/xsiTE/xsi";
                ASSERT_EQ(SUCCESS, tixiUpdateDoubleElement(tixi, xsiTE.c_str(), 1.0, "%g"));
            });
            if (bluntTE) {
                // open the trailing edge of the wing airfoil (points run from lower to upper trailing edge)
                const char* zPath =
                    "/cpacs/vehicles/profiles/wingAirfoils/wingAirfoil[@uID='D150_VAMP_W_SupCritProf1']/pointList/z";
                char* z = nullptr;
                ASSERT_EQ(SUCCESS, tixiGetTextElement(tixi, zPath, &z));
                std::string zs(z);
                zs = "-0.004" + zs.substr(zs.find(';'), zs.rfind(';') - zs.find(';')) + ";0.004";
                ASSERT_EQ(SUCCESS, tixiUpdateTextElement(tixi, zPath, zs.c_str()));
            }
        });

        const auto& spoiler = config.Spoiler(kSpoiler4);
        PNamedShape shape;
        ASSERT_NO_THROW(shape = spoiler.GetFlapShape());
        EXPECT_TRUE(BRepCheck_Analyzer(shape->Shape()).IsValid());
        EXPECT_EQ(1, SolidCount(shape->Shape()));
        EXPECT_GT(Volume(shape->Shape()), 0.);
    }
}

TEST(TiglControlSurfaceSpoilerModified, spoilerWithoutStepsIsSkipped)
{
    TixiDocumentHandle tixi = -1;
    ASSERT_EQ(SUCCESS, tixiOpenDocument(kFile, &tixi));
    const std::string step = kSpoiler4Xp + "/path/steps/step[1]";
    while (tixiCheckElement(tixi, step.c_str()) == SUCCESS) {
        ASSERT_EQ(SUCCESS, tixiRemoveElement(tixi, step.c_str()));
    }

    // reading the spoiler fails, so the configuration is opened without it
    TiglCPACSConfigurationHandle tigl = -1;
    ASSERT_EQ(TIGL_SUCCESS, tiglOpenCPACSConfiguration(tixi, kConfig, &tigl));
    int count = 0;
    EXPECT_EQ(TIGL_SUCCESS, tiglGetControlSurfaceCount(tigl, kCompSeg, &count));
    EXPECT_EQ(10, count); // 3 trailing edge devices, 3 leading edge devices, 4 spoilers

    tiglCloseCPACSConfiguration(tigl);
    tixiCloseDocument(tixi);
}

TEST(TiglControlSurfaceSpoilerModified, leadingEdgeShapeIsIgnored)
{
    double defaultVolume = 0.;
    {
        ModifiedConfiguration config([](TixiDocumentHandle) {});
        defaultVolume = Volume(config.Spoiler(kSpoiler4).GetFlapShape()->Shape());
    }

    ModifiedConfiguration config([](TixiDocumentHandle tixi) {
        AddToBothBorders(tixi, [&](const std::string& border) {
            ASSERT_EQ(SUCCESS, tixiCreateElement(tixi, border.c_str(), "leadingEdgeShape"));
            std::string les = border + "/leadingEdgeShape";
            ASSERT_EQ(SUCCESS, tixiAddDoubleElement(tixi, les.c_str(), "relHeightLE", 0.2, "%g"));
            ASSERT_EQ(SUCCESS, tixiAddDoubleElement(tixi, les.c_str(), "xsiUpperSkin", 0.5, "%g"));
            ASSERT_EQ(SUCCESS, tixiAddDoubleElement(tixi, les.c_str(), "xsiLowerSkin", 0.5, "%g"));
        });
    });

    // built as if the border defined no shape
    EXPECT_NEAR(defaultVolume, Volume(config.Spoiler(kSpoiler4).GetFlapShape()->Shape()), 1e-9 * defaultVolume);
}

TEST(TiglControlSurfaceSpoilerModified, airfoilBorders)
{
    ModifiedConfiguration config([](TixiDocumentHandle tixi) {
        AddToBothBorders(tixi, [&](const std::string& border) {
            ASSERT_EQ(SUCCESS, tixiCreateElement(tixi, border.c_str(), "airfoil"));
            std::string airfoil = border + "/airfoil";
            ASSERT_EQ(SUCCESS, tixiAddTextElement(tixi, airfoil.c_str(), "airfoilUID", "D150_VAMP_W_SupCritProf1"));
            ASSERT_EQ(SUCCESS, tixiAddDoubleElement(tixi, airfoil.c_str(), "rotX", 0., "%g"));
            ASSERT_EQ(SUCCESS, tixiAddDoubleElement(tixi, airfoil.c_str(), "scalY", 1., "%g"));
            ASSERT_EQ(SUCCESS, tixiAddDoubleElement(tixi, airfoil.c_str(), "scalZ", 1., "%g"));
        });
    });

    const auto& spoiler = config.Spoiler(kSpoiler4);
    ASSERT_TRUE(spoiler.GetOuterShape().GetInnerBorder().HasAirfoil());
    TopoDS_Shape shape = spoiler.GetFlapShape()->Shape();
    EXPECT_TRUE(BRepCheck_Analyzer(shape).IsValid());
    EXPECT_EQ(1, SolidCount(shape));

    // the loft of the airfoils is used as is, without intersecting it with the wing
    const double volume = Volume(shape);
    EXPECT_GT(volume, 0.);
    EXPECT_NEAR(volume, Volume(spoiler.GetCutOutShape()->Shape()), 1e-9 * volume);

    // the airfoil spans the border from xsiLE to xsiTE
    const auto probe = BorderProbes(spoiler)[0];
    EXPECT_TRUE(probe.Heights(shape, -0.01).empty());
    EXPECT_EQ(2u, probe.Heights(shape, 0.5).size());
    EXPECT_TRUE(probe.Heights(shape, 1.01).empty());
}

TEST(TiglControlSurfaceSpoilerModified, hingeTranslationsAreApplied)
{
    ModifiedConfiguration config([](TixiDocumentHandle tixi) {
        const std::string step = kSpoiler4Xp + "/path/steps/step[2]";
        ASSERT_EQ(SUCCESS, tixiUpdateDoubleElement(tixi, (step + "/innerHingeTranslation/z").c_str(), 0.1, "%g"));
        ASSERT_EQ(SUCCESS, tixiUpdateDoubleElement(tixi, (step + "/outerHingeTranslation/z").c_str(), 0.1, "%g"));
    });

    auto& spoiler      = config.Spoiler(kSpoiler4);
    const gp_Pnt inner = spoiler.GetInnerHingePoint();
    const gp_Pnt outer = spoiler.GetOuterHingePoint();
    spoiler.SetControlParameter(1.);
    const gp_Trsf trsf = spoiler.GetFlapTransform();

    EXPECT_NEAR(0., inner.Transformed(trsf).Distance(inner.Translated(gp_Vec(0., 0., 0.1))), 1e-8);
    EXPECT_NEAR(0., outer.Transformed(trsf).Distance(outer.Translated(gp_Vec(0., 0., 0.1))), 1e-8);
}
