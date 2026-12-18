/*
* Copyright (C) 2007-2013 German Aerospace Center (DLR/SC)
*
* Created: 2010-08-13 Markus Litz <Markus.Litz@dlr.de>
* Changed: $Id: TIGLCreatorDocument.cpp 226 2012-10-23 19:18:29Z martinsiggel $
*
* Version: $Revision: 226 $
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

#include "TIGLCreatorDocument.h"
#include "TIGLCreatorWindow.h"
#include "TIGLCreatorScopedCommand.h"
#include "TIGLCreatorSelectWingAndFlapStatusDialog.h"
#include "CTiglError.h"

// QT Stuff
#include <qnamespace.h>
#include <QMessageBox>
#include <QInputDialog>
#include <QStatusBar>
#include <QFileInfo>
#include <QFileDialog>
#include <QApplication>

#include <string.h>

// OpenCascade Stuff
#include <AIS_Shape.hxx>
#include <AIS_InteractiveContext.hxx>
#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepMesh_IncrementalMesh.hxx>
#include <TopoDS_Shell.hxx>
#include <Poly_Triangulation.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakeVertex.hxx>
#include <BRepBuilderAPI_Transform.hxx>
#include <BRepBuilderAPI_MakeWire.hxx>
#include <gce_MakeLin.hxx>
#include <GC_MakeSegment.hxx>
#include <BRepBndLib.hxx>
#include <Standard_Failure.hxx>

// TIGLCreator includes
#include "CPACSProfileGeometry.h"
#include "TIGLCreatorInternal.h"
#include "TIGLCreatorVTKExportDialog.h"
#include "CCPACSConfigurationManager.h"
#include "CCPACSFarField.h"
#include "CCPACSExternalObject.h"
#include "TIGLCreatorInputoutput.h"
#include "ISession_Point.h"
#include "ISession_Text.h"
#include "CTiglPoint.h"
#include "CTiglError.h"
#include "TIGLCreatorSettings.h"
#include "CTiglTransformation.h"
#include "CTiglIntersectionCalculation.h"
#include "TIGLCreatorWindow.h"
#include "TIGLCreatorEtaXsiDialog.h"
#include "TIGLCreatorDrawVectorDialog.h"
#include "TIGLCreatorFuseDialog.h"
#include "TIGLCreatorShapeIntersectionDialog.h"
#include "CTiglExportVtk.h"
#include "tiglcommonfunctions.h"
#include "CTiglFusePlane.h"
#include "CTiglWingProfilePointList.h"
#include "CCPACSWingSegment.h"
#include "CCPACSFuselageSegment.h"
#include "CCPACSGenericSystem.h"
#include "tiglcommonfunctions.h"
#include "CTiglPoint.h"
#include "CTiglExportCollada.h"
#include "CNamedShape.h"
#include "TiglSymmetryAxis.h"
#include "CCPACSWingCSStructure.h"
#include "CCPACSWingSparSegment.h"
#include "CCPACSWingRibsDefinition.h"
#include "CTiglAttachedRotorBlade.h"
#include "TIGLGeometryChoserDialog.h"
#include "CCPACSEnginePylon.h"
#include "generated/CPACSTrailingEdgeDevices.h"
#include "CCPACSTrailingEdgeDevice.h"
#include "generated/CPACSLeadingEdgeDevices.h"
#include "CCPACSLeadingEdgeDevice.h"
#include "generated/CPACSSpoilers.h"
#include "CCPACSSpoiler.h"
#include "CCPACSFuselage.h"

#define max(a, b) ((a) > (b) ? (a) : (b))

#ifdef _MSC_VER
#define strdup(str) _strdup((str))
#endif

#define START_COMMAND()                                                                                                \
    TIGLCreatorScopedCommand command(app->getConsole());                                                               \
    Q_UNUSED(command);

double getAbsDeflection(const TopoDS_Shape& theShape, double relDeflection)
{
    double aDeflection = relDeflection;
    Bnd_Box aBndBox;
    BRepBndLib::Add(theShape, aBndBox, Standard_False);
    if (!aBndBox.IsVoid()) {
        Standard_Real aXmin, aYmin, aZmin, aXmax, aYmax, aZmax;
        aBndBox.Get(aXmin, aYmin, aZmin, aXmax, aYmax, aZmax);
        aDeflection *= max(max(aXmax - aXmin, aYmax - aYmin), aZmax - aZmin);
    }

    return aDeflection;
}

TIGLCreatorDocument::TIGLCreatorDocument(TIGLCreatorWindow* parentWidget)
    : QObject(parentWidget)
    , m_flapsDialog(new TIGLCreatorSelectWingAndFlapStatusDialog(this, parentWidget))
    , modifiedSinceLastSave(false)
{
    app           = parentWidget;
    m_cpacsHandle = -1;
}

TIGLCreatorDocument::~TIGLCreatorDocument()
{
    closeCpacsConfiguration();
    m_cpacsHandle = -1;
}

void TIGLCreatorDocument::writeToStatusBar(const QString& text)
{
    app->statusBar()->showMessage(text);
    qApp->processEvents();
}

void TIGLCreatorDocument::displayError(const QString& text, const QString& header)
{
    app->displayErrorMessage(text, header);
}

void TIGLCreatorDocument::displayTiglError(const QString& msg, TiglReturnCode ret)
{
    displayError(QString("%1 Error code: %2").arg(msg).arg(tiglGetErrorString(ret)), "TIGL Error");
}

char* TIGLCreatorDocument::qstringToCstring(const QString& text)
{
    return strdup((const char*)text.toLatin1());
}

void TIGLCreatorDocument::configurationModifiedSinceLastSave()
{
    modifiedSinceLastSave = true;
}

void TIGLCreatorDocument::configurationSaved()
{
    modifiedSinceLastSave = false;
}

bool TIGLCreatorDocument::isConfigurationModifiedSinceLastSave()
{
    return modifiedSinceLastSave;
}

TiglReturnCode TIGLCreatorDocument::openCpacsConfigurationFromString(const std::string cpacsFileContent, const QString& config_uid)
{
    START_COMMAND()

    app->getScene()->getContext()->SetDisplayMode(AIS_Shaded, Standard_False);

    TixiDocumentHandle tixiHandle = -1;

    ReturnCode tixiRet = tixiImportFromString(cpacsFileContent.c_str(), &tixiHandle);
    if (tixiRet == NOT_WELL_FORMED) {
        displayError(QString("Error in function <u>tixiImportFromString</u> when trying to open the template file. "
                             "File not well-formed in XML-style. Error code: %1")
                         .arg(tixiRet),
                     "TIXI Error");
        return TIGL_XML_ERROR;
    }
    if (tixiRet != SUCCESS) {
        displayError(
            QString(
                "Error in function <u>tixiImportFromString</u> when trying to open the template file. Error code: %1")
                .arg(tixiRet),
            "TIXI Error");
        return TIGL_XML_ERROR;
    }

    return openCpacsConfiguration(tixiHandle, "", config_uid);
}

TiglReturnCode TIGLCreatorDocument::openCpacsConfigurationFromFile(const QString& fileName, const QString& config_uid)
{
    START_COMMAND()

    app->getScene()->getContext()->SetDisplayMode(AIS_Shaded, Standard_False);

    TixiDocumentHandle tixiHandle = -1;

    char* cfileName    = strdup((const char*)fileName.toLatin1());
    ReturnCode tixiRet = tixiOpenDocument(cfileName, &tixiHandle);
    if (tixiRet != SUCCESS) {
        displayError(QString("Error in function <u>tixiOpenDocument</u> when opening <br>file <i>" + fileName +
                             "</i>. Error code: %1")
                         .arg(tixiRet),
                     "TIXI Error");
        return TIGL_XML_ERROR;
    }

    return openCpacsConfiguration(tixiHandle, fileName, config_uid);
}

TiglReturnCode TIGLCreatorDocument::openCpacsConfiguration(TixiDocumentHandle& tixiHandle, const QString& fileName, const QString& config_uid)
{
    QStringList configurations;
    ReturnCode tixiRet;
    // read configuration names
    int countAircrafts   = 0;
    int countRotorcrafts = 0;
    tixiRet              = tixiGetNamedChildrenCount(tixiHandle, CPACS_XPATH_AIRCRAFT, "model", &countAircrafts);
    tixiRet              = tixiGetNamedChildrenCount(tixiHandle, CPACS_XPATH_ROTORCRAFT, "model", &countRotorcrafts);
    for (int i = 0; i < countAircrafts; i++) {
        char* text;
        std::stringstream xpath;
        xpath << CPACS_XPATH_AIRCRAFT_MODEL << "[" << i + 1 << "]";
        tixiRet = tixiGetTextAttribute(tixiHandle, xpath.str().c_str(), "uID", &text);
        if (tixiRet == SUCCESS) {
            configurations << text;
        }
        else {
            displayError(QString("Error: missing uID for aircraft model %1!").arg(i), "TIXI Error");
            return TIGL_OPEN_FAILED;
        }
    }
    for (int i = 0; i < countRotorcrafts; i++) {
        char* text;
        std::stringstream xpath;
        xpath << CPACS_XPATH_ROTORCRAFT_MODEL << "[" << i + 1 << "]";
        tixiRet = tixiGetTextAttribute(tixiHandle, xpath.str().c_str(), "uID", &text);
        if (tixiRet == SUCCESS) {
            configurations << text;
        }
        else {
            displayError(QString("Error: missing uID for rotorcraft model %1!").arg(i), "TIXI Error");
            return TIGL_OPEN_FAILED;
        }
    }

    // If the current function is called from openCpacsConfigurationFromString(...), there is no file name
    // Hence, no file name can be passed as an argument and the default value (-> empty QString) is used.
    // This check is done at some more places in this function
    if (!fileName.isEmpty()) {
        // set the debug data output directory relative to the opened file
        tiglSetDebugDataDirectory((QFileInfo(fileName).dir().path().toStdString() + "/CrashInfo").c_str());
    }

    // Get configuration from user and open with TIGL
    TiglReturnCode tiglRet = TIGL_UNINITIALIZED;
    if (countRotorcrafts + countAircrafts == 0) {
        // no configuration present
        if (!fileName.isEmpty()) {
            loadedConfigurationFileName = fileName;
        }
        return TIGL_UNINITIALIZED;
    }
    else if (countRotorcrafts + countAircrafts == 1) {
        tiglRet = tiglOpenCPACSConfiguration(tixiHandle, config_uid.toStdString().c_str(), &m_cpacsHandle);
    }
    else {
        if (config_uid.isEmpty()) {
            bool ok;
            QString item = QInputDialog::getItem(app, tr("Select CPACS Configuration"), tr("Available Configurations:"),
                                                configurations, 0, false, &ok);
            if (ok && !item.isEmpty()) {
                tiglRet = tiglOpenCPACSConfiguration(tixiHandle, strdup((const char*)item.toLatin1()), &m_cpacsHandle);
            }
        } else {
            tiglRet = tiglOpenCPACSConfiguration(tixiHandle, config_uid.toStdString().c_str(), &m_cpacsHandle);
        }
    }

    if (tiglRet != TIGL_SUCCESS) {
        tixiCloseDocument(tixiHandle);
        m_cpacsHandle = -1;
        displayError(QString("<u>tiglOpenCPACSConfiguration</u> returned %1").arg(tiglGetErrorString(tiglRet)),
                     "Error while reading in CPACS configuration");
        return tiglRet;
    }
    drawConfiguration();
    if (!fileName.isEmpty()) {
        loadedConfigurationFileName = fileName;
    }
    return TIGL_SUCCESS;
}

void TIGLCreatorDocument::closeCpacsConfiguration()
{
    if (m_cpacsHandle < 1) {
        return;
    }

    TixiDocumentHandle tixiHandle = -1;
    tiglGetCPACSTixiHandle(m_cpacsHandle, &tixiHandle);

    tiglCloseCPACSConfiguration(m_cpacsHandle);
    m_cpacsHandle = -1;

    if (tixiHandle > 0) {
        tixiCloseDocument(tixiHandle);
    }

    emit documentUpdated(m_cpacsHandle);
}

/**
 * Re-reads the CPACS configuration.
 */
void TIGLCreatorDocument::updateConfiguration()
{
    // Right now, we just close the tigl session and open a new one
    if (!loadedConfigurationFileName.isEmpty()) {
        START_COMMAND()
        tiglCloseCPACSConfiguration(m_cpacsHandle);
        m_cpacsHandle = -1;
        app->getScene()->deleteAllObjects();
        openCpacsConfigurationFromFile(loadedConfigurationFileName);
        emit documentUpdated(m_cpacsHandle);
    }
}

// Returns the CPACS configuration
tigl::CCPACSConfiguration& TIGLCreatorDocument::GetConfiguration() const
{
    tigl::CCPACSConfigurationManager& manager = tigl::CCPACSConfigurationManager::GetInstance();
    return manager.GetConfiguration(m_cpacsHandle);
}

QString TIGLCreatorDocument::GetLoadedConfigurationFileName() const
{
    return loadedConfigurationFileName;
}

void TIGLCreatorDocument::SetLoadedConfigurationFileName(const QString& configurationFileName)
{
    loadedConfigurationFileName = configurationFileName;
}

// creates triangulation of shape
// returns true, of mesh was done
bool meshShape(const TopoDS_Shape& loft, double rel_deflection)
{
    // Now we build the triangulation of the loft. To determine a reasonable
    // value for the deflection (see OpenCascade documentation), we build the
    // bounding box around the loft. The greatest dimension of the bounding
    // box is then used as a measure for the deflection.
    Bnd_Box boundingBox;
    BRepBndLib::Add(loft, boundingBox);
    Standard_Real xmin, ymin, zmin, xmax, ymax, zmax;
    boundingBox.Get(xmin, ymin, zmin, xmax, ymax, zmax);

    Standard_Real xdist = xmax - xmin;
    Standard_Real ydist = ymax - ymin;
    Standard_Real zdist = zmax - zmin;

    double dist = max(max(xdist, ydist), zdist);

    double deflection = max(rel_deflection, dist * rel_deflection);
    if (!BRepTools::Triangulation(loft, deflection)) {
        BRepTools::Clean(loft);
        BRepMesh_IncrementalMesh(loft, deflection);
        return true;
    }
    else {
        return false;
    }
}

// Wing and Rotor Blade Selection Dialog
QString TIGLCreatorDocument::dlgGetWingOrRotorBladeSelection()
{
    QStringList wings;
    bool ok;

    // Initialize wing list
    tigl::CCPACSConfiguration& config = GetConfiguration();
    int wingCount                     = static_cast<int>(config.GetWingCount());
    for (int i = 1; i <= wingCount; i++) {
        tigl::CCPACSWing& wing = config.GetWing(i);
        std::string name       = wing.GetUID();
        if (name.empty()) {
            name = "Unknown wing";
        }
        wings << name.c_str();
    }

    QString choice =
        QInputDialog::getItem(app, tr("Select Wing or Rotor Blade"), tr("Available Wings:"), wings, 0, false, &ok);
    if (ok) {
        return choice;
    }
    else {
        return "";
    }
}

// Wing selection Dialog
QString TIGLCreatorDocument::dlgGetWingSelection(const QString& wingUid)
{
    QStringList wings;
    bool ok;

    // Initialize wing list
    tigl::CCPACSConfiguration& config = GetConfiguration();

    if (wingUid.isEmpty()) {
        int wingCount                     = static_cast<int>(config.GetWingCount());
        for (int i = 1; i <= wingCount; i++) {
            tigl::CCPACSWing& wing = config.GetWing(i);
            if (!wing.IsRotorBlade()) {
                std::string name = wing.GetUID();
                if (name.empty()) {
                    name = "Unknown wing";
                }
                wings << name.c_str();
            }
        }
    }
    else {
        return wingUid;
    }

    QString choice = QInputDialog::getItem(app, tr("Select Wing"), tr("Available Wings:"), wings, 0, false, &ok);
    if (ok) {
        return choice;
    }
    else {
        return "";
    }
}

// Wing Component Segment selection Dialog
QString TIGLCreatorDocument::dlgGetWingComponentSegmentSelection(const QString& wingUID)
{
    QStringList compSegs;
    bool ok;

    tigl::CCPACSConfiguration& config = GetConfiguration();
    if (wingUID.isEmpty()) {
    
        int wingCount                     = static_cast<int>(config.GetWingCount());
        for (int i = 1; i <= wingCount; i++) {
            tigl::CCPACSWing& wing = config.GetWing(i);
            if (wing.IsRotorBlade()) {
                continue;
            }
            // Get all component segments
            for (int j = 1; j <= wing.GetComponentSegmentCount(); ++j) {
                tigl::CCPACSWingComponentSegment& segment = wing.GetComponentSegment(j);
                compSegs << segment.GetUID().c_str();
            }
        }
    }
    else {
        tigl::CCPACSWing& wing = config.GetWing(wingUID.toStdString());
        if (wing.IsRotorBlade()) {
                throw tigl::CTiglError("Selected wing is a rotor blade!", TIGL_ERROR);
            }
        // Only get component segments of the selected wing
        for (int j = 1; j <= wing.GetComponentSegmentCount(); ++j) {
            tigl::CCPACSWingComponentSegment& segment = wing.GetComponentSegment(j);
            compSegs << segment.GetUID().c_str();
        }
        if (wing.GetComponentSegmentCount() == 1 && !compSegs.empty()) {
            return compSegs[0];
        }
    }

    QString choice = QInputDialog::getItem(app, tr("Select Component Segment"), tr("Available Component Segments:"),
                                           compSegs, 0, false, &ok);
    if (ok) {
        return choice;
    }
    else {
        return "";
    }
}

// Wing Segment selection Dialog
QString TIGLCreatorDocument::dlgGetWingSegmentSelection()
{
    QStringList segs;
    bool ok;

    // Initialize wing list
    tigl::CCPACSConfiguration& config = GetConfiguration();
    int wingCount                     = static_cast<int>(config.GetWingCount());
    for (int i = 1; i <= wingCount; i++) {
        tigl::CCPACSWing& wing = config.GetWing(i);
        if (wing.IsRotorBlade()) {
            continue;
        }
        for (int j = 1; j <= wing.GetSegmentCount(); ++j) {
            tigl::CCPACSWingSegment& segment = wing.GetSegment(j);
            std::string name                 = segment.GetUID();
            if (name.empty()) {
                name = "Unknown segment";
            }
            segs << name.c_str();
        }
    }

    QString choice = QInputDialog::getItem(app, tr("Select Segment"), tr("Available Segments:"), segs, 0, false, &ok);
    if (ok) {
        return choice;
    }
    else {
        return "";
    }
}

// Wing profile Dialog
QString TIGLCreatorDocument::dlgGetWingProfileSelection()
{
    QStringList wingProfiles;
    bool ok;

    // Initialize wing list
    tigl::CCPACSConfiguration& config = GetConfiguration();
    if (config.GetWingProfiles()) {
        for (const auto& profile : config.GetWingProfiles()->GetWingAirfoils()) {
            std::string profileUID = profile->GetUID();
            wingProfiles << profileUID.c_str();
        }
    }
    QString choice = QInputDialog::getItem(app, tr("Select Wing Profile"), tr("Available Wing Profiles:"), wingProfiles,
                                           0, false, &ok);
    if (ok) {
        return choice;
    }
    else {
        return "";
    }
}

// Rotor selection Dialog
QString TIGLCreatorDocument::dlgGetRotorSelection(const QString& rotorUid)
{
    QStringList rotors;
    bool ok;
    if (!rotorUid.isEmpty()) {
        return rotorUid;
    }
    // Initialize rotorBlade list
    tigl::CCPACSConfiguration& config = GetConfiguration();
    int rotorCount                    = static_cast<int>(config.GetRotorCount());
    for (int i = 1; i <= rotorCount; i++) {
        tigl::CCPACSRotor& rotor = config.GetRotor(i);
        std::string name         = rotor.GetUID();
        if (name.empty()) {
            name = "Unknown rotor";
        }
        rotors << name.c_str();
    }

    QString choice = QInputDialog::getItem(app, tr("Select Rotor"), tr("Available Rotors:"), rotors, 0, false, &ok);
    if (ok) {
        return choice;
    }
    else {
        return "";
    }
}

// Rotor Blade selection Dialog
QString TIGLCreatorDocument::dlgGetRotorBladeSelection(const QString& rotorBladeUid)
{
    QStringList wings;
    bool ok;
    if (!rotorBladeUid.isEmpty()) {
        return rotorBladeUid;
    }
    // Initialize wing list
    tigl::CCPACSConfiguration& config = GetConfiguration();
    int wingCount                     = static_cast<int>(config.GetWingCount());
    for (int i = 1; i <= wingCount; i++) {
        tigl::CCPACSWing& wing = config.GetWing(i);
        if (wing.IsRotorBlade()) {
            std::string name = wing.GetUID();
            if (name.empty()) {
                name = "Unknown rotor blade";
            }
            wings << name.c_str();
        }
    }

    QString choice =
        QInputDialog::getItem(app, tr("Select Rotor Blade"), tr("Available Rotor Blades:"), wings, 0, false, &ok);
    if (ok) {
        return choice;
    }
    else {
        return "";
    }
}

// Rotor Blade Component Segment Selection Dialog
QString TIGLCreatorDocument::dlgGetRotorBladeComponentSegmentSelection(const QString& rotorBladeCompSegUid)
{
    QStringList compSegs;
    bool ok;

    if (!rotorBladeCompSegUid.isEmpty()) {
        return rotorBladeCompSegUid;
    }
    // Initialize wing list
    tigl::CCPACSConfiguration& config = GetConfiguration();
    int wingCount                     = static_cast<int>(config.GetWingCount());
    for (int i = 1; i <= wingCount; i++) {
        tigl::CCPACSWing& wing = config.GetWing(i);
        if (wing.IsRotorBlade()) {
            for (int j = 1; j <= wing.GetComponentSegmentCount(); ++j) {
                tigl::CCPACSWingComponentSegment& segment = wing.GetComponentSegment(j);
                compSegs << segment.GetUID().c_str();
            }
        }
    }

    QString choice = QInputDialog::getItem(app, tr("Select Component Segment"), tr("Available Component Segments:"),
                                           compSegs, 0, false, &ok);
    if (ok) {
        return choice;
    }
    else {
        return "";
    }
}

// Rotor Blade Segment Selection Dialog
QString TIGLCreatorDocument::dlgGetRotorBladeSegmentSelection()
{
    QStringList segs;
    bool ok;

    // Initialize wing list
    tigl::CCPACSConfiguration& config = GetConfiguration();
    int wingCount                     = static_cast<int>(config.GetWingCount());
    for (int i = 1; i <= wingCount; i++) {
        tigl::CCPACSWing& wing = config.GetWing(i);
        if (wing.IsRotorBlade()) {
            for (int j = 1; j <= wing.GetSegmentCount(); ++j) {
                tigl::CCPACSWingSegment& segment = wing.GetSegment(j);
                std::string name                 = segment.GetUID();
                if (name.empty()) {
                    name = "Unknown segment";
                }
                segs << name.c_str();
            }
        }
    }

    QString choice = QInputDialog::getItem(app, tr("Select Segment"), tr("Available Segments:"), segs, 0, false, &ok);
    if (ok) {
        return choice;
    }
    else {
        return "";
    }
}

// Rotor Profile Dialog
QString TIGLCreatorDocument::dlgGetRotorProfileSelection()
{
    QStringList wingProfiles;
    bool ok;

    // Initialize wing list
    tigl::CCPACSConfiguration& config = GetConfiguration();
    if (config.GetRotorProfiles()) {
        for (const auto& profile : config.GetRotorProfiles()->GetRotorAirfoils()) {
            wingProfiles << profile->GetUID().c_str();
        }
    }

    QString choice = QInputDialog::getItem(app, tr("Select Rotor Profile"), tr("Available Rotor Profiles:"),
                                           wingProfiles, 0, false, &ok);
    if (ok) {
        return choice;
    }
    else {
        return "";
    }
}

// Fuselage selection Dialog
QString TIGLCreatorDocument::dlgGetFuselageSelection(const QString& Uid)
{
    QStringList fuselages;
    bool ok;

    if (!Uid.isEmpty()) {
        return Uid;
    }
    // Initialize fuselage list
    tigl::CCPACSConfiguration& config = GetConfiguration();
    int fuselageCount                 = static_cast<int>(config.GetFuselageCount());
    for (int i = 1; i <= fuselageCount; i++) {
        auto& fuselage   = config.GetFuselage(i);
        std::string name = fuselage.GetUID();
        if (name.empty()) {
            name = "Unknown fuselage";
        }
        fuselages << name.c_str();
    }
    QString choice =
        QInputDialog::getItem(app, tr("Select Fuselage"), tr("Available Fuselages:"), fuselages, 0, false, &ok);
    if (ok) {
        return choice;
    }
    else {
        return "";
    }
}

// Fuselage Segment selection Dialog
QString TIGLCreatorDocument::dlgGetFuselageSegmentSelection()
{
    QStringList segs;
    bool ok;

    // Initialize fuselage list
    tigl::CCPACSConfiguration& config = GetConfiguration();
    int fuselageCount                 = static_cast<int>(config.GetFuselageCount());
    for (int i = 1; i <= fuselageCount; i++) {
        auto& fuselage = config.GetFuselage(i);
        for (int j = 1; j <= fuselage.GetSegmentCount(); ++j) {
            tigl::CCPACSFuselageSegment& segment = fuselage.GetSegment(j);
            std::string name                     = segment.GetUID();
            if (name.empty()) {
                name = "Unknown segment";
            }
            segs << name.c_str();
        }
    }

    QString choice = QInputDialog::getItem(app, tr("Select Segment"), tr("Available Segments:"), segs, 0, false, &ok);
    if (ok) {
        return choice;
    }
    else {
        return "";
    }
}

// Fuselage profile Dialog
QString TIGLCreatorDocument::dlgGetFuselageProfileSelection()
{
    QStringList fuselageProfiles;
    bool ok;

    // Initialize fuselage list
    tigl::CCPACSConfiguration& config = GetConfiguration();
    int profileCount                  = static_cast<int>(config.GetFuselageProfileCount());
    for (int i = 1; i <= profileCount; i++) {
        tigl::CCPACSFuselageProfile& profile = config.GetFuselageProfile(i);
        const std::string& profileUID        = profile.GetUID();
        const std::string& name              = profile.GetName();
        fuselageProfiles << profileUID.c_str();
    }

    QString choice = QInputDialog::getItem(app, tr("Select Fuselage Profile"), tr("Available Fuselage Profiles:"),
                                           fuselageProfiles, 0, false, &ok);
    if (ok) {
        return choice;
    }
    else {
        return "";
    }
}

void TIGLCreatorDocument::drawComponentByUID(const QString& uid)
{
    typedef void (TIGLCreatorDocument::*Callback)(const QString&);
    typedef std::map<TiglGeometricComponentType, Callback> CallbackMap;

    // define some component specific draw commands
    CallbackMap callbacks;
    callbacks[TIGL_COMPONENT_ROTOR] = &TIGLCreatorDocument::drawRotorByUID;

    try {
        START_COMMAND()
        if (GetConfiguration().GetUIDManager().HasGeometricComponent(uid.toStdString())) {
            tigl::ITiglGeometricComponent& component = GetConfiguration().GetUIDManager().GetGeometricComponent(uid.toStdString());

            auto found = callbacks.find(component.GetComponentType());
            if (found != callbacks.end()) {
                // call the draw function
                (this->*found->second)(uid);
                return;
            }

            if (!app->getScene()->GetShapeManager().HasShapeEntry(uid.toStdString())) {
                PNamedShape loft = component.GetLoft();

                if (loft) {
                    double opacity = 0;
                    bool shaded = true;
                    // By default, we display the wing without cutouts (for performance).
                    // Therefore, it is visually better to display the flaps using a wireframe rendering by default
                    if (component.GetComponentType() == TIGL_COMPONENT_CONTROL_SURFACE_DEVICE) {
                        shaded = false;
                    }

                    auto shape = app->getScene()->displayShape(loft, true, getDefaultShapeColor(), opacity, shaded);
                    app->getScene()->GetShapeManager().addObject(uid.toStdString(), shape);

                    auto* geometricComp = dynamic_cast<tigl::CTiglAbstractGeometricComponent*>(&component);
                    if (geometricComp) {
                        PNamedShape mirroredLoft = geometricComp->GetMirroredLoft();
                        if (mirroredLoft) {
                            auto mirroredShape = app->getScene()->displayShape(mirroredLoft, true, getDefaultShapeSymmetryColor(), opacity, shaded);
                            app->getScene()->GetShapeManager().addObject(uid.toStdString(), mirroredShape);
                            // Respect a previously chosen "Show Symmetry" preference (e.g. from the
                            // Display Options panel), which must survive this shape being re-created.
                            if (!app->getScene()->GetShapeManager().GetSymmetryVisible(uid.toStdString())) {
                                app->getScene()->getContext()->Erase(mirroredShape, Standard_False);
                            }
                        }
                    }
                }
            }
            else {
                IObjectList objects = app->getScene()->GetShapeManager().GetIObjectsFromShapeName(uid.toStdString());
                if (objects.empty()) {
                    throw tigl::CTiglError("No object found for component with uid \"" + uid.toStdString() + "\"");
                    return;
                }
                if (objects[0]->Shape() != component.GetLoft()->Shape()) {
                    objects[0]->SetShape(component.GetLoft()->Shape());
                }
                if (objects.size() > 1) {
                    auto* geometricComp = dynamic_cast<tigl::CTiglAbstractGeometricComponent*>(&component);
                    if (geometricComp) {
                        if (geometricComp->GetMirroredLoft()) {
                            if (objects[1]->Shape() != geometricComp->GetMirroredLoft()->Shape()) {
                                objects[1]->SetShape(geometricComp->GetMirroredLoft()->Shape());
                            }
                        }
                    }
                }
                bool symmetryVisible = app->getScene()->GetShapeManager().GetSymmetryVisible(uid.toStdString());
                for (std::size_t i = 0; i < objects.size(); ++i) {
                    auto& obj = objects[i];
                    // objects[1], if present, is the mirrored/symmetry shape (see addObject() calls
                    // above): keep it hidden if the user turned off "Show Symmetry" for this uid.
                    if (i == 1 && !symmetryVisible) {
                        app->getScene()->getContext()->Erase(obj, Standard_False);
                    }
                    else {
                        app->getScene()->getContext()->Display(obj, Standard_False);
                    }
                }
                app->getScene()->getViewer()->Update();
            }
        }
    }
    catch (tigl::CTiglError& err) {
        displayError("Cannot display \"" + uid + "\": " + err.what());
    }
    catch (const Standard_Failure& err) {
        displayError("Cannot display \"" + uid + "\": " + err.GetMessageString());
    }
    catch (...) {
        displayError("Cannot display \"" + uid + "\": unknown error.");
    }
}

void TIGLCreatorDocument::drawControlPointNet()
{
    auto pre_filter = [](auto* shape) {
        return shape != nullptr &&
            shape->GetComponentType() != TIGL_COMPONENT_PLANE &&
            shape->GetComponentType() != TIGL_COMPONENT_CROSS_BEAM_STRUT;
    };

    TIGLGeometryChoserDialog dialog(GetConfiguration().GetUIDManager(), app, pre_filter);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    START_COMMAND()
    foreach (QString componentUID, dialog.GetSelectedUids()) {
        drawControlPointNetByUID(componentUID);
    }
}

void TIGLCreatorDocument::drawControlPointNetByUID(const QString& uid)
{
    removeAirfoil();
    try {
        tigl::ITiglGeometricComponent& component = GetConfiguration().GetUIDManager().GetGeometricComponent(uid.toStdString());
        PNamedShape loft = component.GetLoft();
        if (loft == nullptr) {
            LOG(WARNING) << "Cannot draw control net: The geometric shape for the component with uid \"" << uid.toStdString() << "\" is invalid.";
            return;
        }
        if (loft->GetFaceCount() == 0) {
            LOG(WARNING) << "Cannot draw control net: The geometric shape for the component with uid \"" << uid.toStdString() << "\" has no faces.";
        }
        int valid_face_count = 0;
        for (int i = 0; i < static_cast<int>(loft->GetFaceCount()); ++i) {
            TopoDS_Face face = GetFace(loft->Shape(), i);

            Handle(Geom_Surface) surf = BRep_Tool::Surface(face);
            if (surf.IsNull()) {
                return;
            }

            Handle(Geom_BSplineSurface) bs = Handle(Geom_BSplineSurface)::DownCast(surf);
            if (bs.IsNull()) {
                return; // not a bspline surface
            }

            valid_face_count++;

            const Standard_Integer uCount = bs->NbUPoles();
            const Standard_Integer vCount = bs->NbVPoles();

            BRep_Builder builder;
            TopoDS_Compound control_point_net;
            builder.MakeCompound(control_point_net);

            // make vertices
            for (Standard_Integer i = 1; i <= uCount; ++i) {
                for (Standard_Integer j = 1; j <= vCount; ++j) {
                    TopoDS_Vertex v = BRepBuilderAPI_MakeVertex(bs->Pole(i, j)).Vertex();
                    builder.Add(control_point_net, v);
                }
            }

            // make wires in v direction
            for (Standard_Integer i = 1; i <= uCount; ++i) {
                auto wire_builder = BRepBuilderAPI_MakeWire();
                for (Standard_Integer j = 1; j < vCount; ++j) {

                    gp_Pnt p = bs->Pole(i, j);
                    gp_Pnt q = bs->Pole(i, j + 1);
                    if (!p.IsEqual(q, Precision::SquareConfusion()) ) {
                        TopoDS_Edge edge = BRepBuilderAPI_MakeEdge(p, q).Edge();
                        wire_builder.Add(edge);
                    }
                }
                if (wire_builder.IsDone()) {
                    builder.Add(control_point_net, wire_builder.Wire());
                }
            }

            // make wires in u direction
            for (Standard_Integer j = 1; j <= vCount; ++j) {
                auto wire_builder = BRepBuilderAPI_MakeWire();
                for (Standard_Integer i = 1; i < uCount; ++i) {

                    gp_Pnt p = bs->Pole(i, j);
                    gp_Pnt q = bs->Pole(i + 1, j);
                    if (!p.IsEqual(q, Precision::SquareConfusion()) ) {
                        TopoDS_Edge edge = BRepBuilderAPI_MakeEdge(p, q).Edge();
                        wire_builder.Add(edge);
                    }
                }
                if (wire_builder.IsDone()) {
                    builder.Add(control_point_net, wire_builder.Wire());
                }
            }

            app->getScene()->displayShape(control_point_net, false, Quantity_NOC_YELLOW);
        }
        if (valid_face_count == 0) {
            LOG(WARNING) << "Cannot draw control net: The geometric shape for the component with uid \"" << uid.toStdString() << "\" has no faces that are a B-Spline surface.";
        }
    }
    catch(tigl::CTiglError& err) {
        displayError("Cannot display control point net for \"" + uid + "\": " + err.what());
    }
}

void TIGLCreatorDocument::drawConfiguration(bool withDuctCutouts)
{
    removeAirfoil();
    tiglConfigurationSetWithDuctCutouts(m_cpacsHandle, (TiglBoolean)withDuctCutouts);

    std::vector<TiglGeometricComponentType> shapesToDraw;
    shapesToDraw.push_back(TIGL_COMPONENT_FUSELAGE);
    shapesToDraw.push_back(TIGL_COMPONENT_WING);
    shapesToDraw.push_back(TIGL_COMPONENT_ROTOR);
    shapesToDraw.push_back(TIGL_COMPONENT_ENGINE_PYLON);
    shapesToDraw.push_back(TIGL_COMPONENT_ENGINE_NACELLE);
    shapesToDraw.push_back(TIGL_COMPONENT_EXTERNAL_OBJECT);

    try {

        tigl::CTiglUIDManager& uidMgr = GetConfiguration().GetUIDManager();

        const tigl::ShapeContainerType& container = uidMgr.GetShapeContainer();

        for (const auto& it : container) {
            tigl::ITiglGeometricComponent* component = it.second;

            if (!component) {
                continue;
            }

            if (std::find(shapesToDraw.begin(), shapesToDraw.end(), component->GetComponentType()) !=
                shapesToDraw.end()) {
                drawComponentByUID(component->GetDefaultedUID().c_str());
            }
        }
    }
    catch (tigl::CTiglError& err) {
        displayError(err.what());
    }
    catch (const Standard_Failure& err) {
        displayError(err.GetMessageString());
    }
    catch (...) {
        displayError("Unknown error.");
    }
}

void TIGLCreatorDocument::drawConfigurationWithDuctCutouts()
{
    app->getScene()->deleteAllObjects();
    drawConfiguration(true);
}

void TIGLCreatorDocument::drawWingProfiles()
{
    removeAirfoil();
    QString wingProfile = dlgGetWingProfileSelection();
    try {
        tigl::CCPACSWingProfile& profile = GetConfiguration().GetWingProfile(wingProfile.toStdString());
        drawAirfoil(profile);
    }
    catch (tigl::CTiglError& ex) {
        displayError(ex.what());
    }
    catch (const Standard_Failure& err) {
        displayError(err.GetMessageString());
    }
    catch (...) {
        displayError("Unknown error.");
    }
}

void TIGLCreatorDocument::drawWingOverlayProfilePoints(const QString& Uid)
{
    removeAirfoil();
    QString wingUid = dlgGetWingSelection(Uid);
    try {
        tigl::CCPACSWing& wing = GetConfiguration().GetWing(wingUid.toStdString());
        drawWingOverlayProfilePoints(wing);
    }
    catch (tigl::CTiglError& ex) {
        displayError(ex.what());
    }
    catch (const Standard_Failure& err) {
        displayError(err.GetMessageString());
    }
    catch (...) {
        displayError("Unknown error.");
    }
}

void TIGLCreatorDocument::drawWingGuideCurves(const QString& uid)
{
    removeAirfoil();
    QString wingUid = dlgGetWingSelection(uid);
    if (wingUid == "") {
        return;
    }

    try {
        tigl::CCPACSWing& wing = GetConfiguration().GetWing(wingUid.toStdString());
        drawWingGuideCurves(wing);
    }
    catch (tigl::CTiglError& ex) {
        displayError(ex.what(), "Error");
    }
    catch (const Standard_Failure& err) {
        displayError(err.GetMessageString(), "Error");
    }
    catch (...) {
        displayError("Unknown error.", "Error");
    }
}

/*
 * Draw guide curves of the input wing
 */
void TIGLCreatorDocument::drawWingGuideCurves(tigl::CCPACSWing& wing)
{
    START_COMMAND()

    TopoDS_Compound guideCurves = wing.GetGuideCurveWires();
    TopoDS_Iterator anIter(guideCurves);
    if (!anIter.More()) {
        displayError("There are no guide curves defined for this wing.", "Cannot compute guide curves.");
        return;
    }

    for (; anIter.More(); anIter.Next()) {
        const TopoDS_Shape& wire = anIter.Value();
        app->getScene()->displayShape(wire, Standard_False, Quantity_NOC_RED);
    }

    //display guide curve points (TODO: these points are not sorted and
    // there are probably duplicates)
    std::vector<gp_Pnt> points = wing.GetGuideCurvePoints();
    for (const auto& point : points) {
        app->getScene()->displayPoint(point, "", Standard_False, 0, 0, 0, 1.);
    }

    app->getScene()->getContext()->UpdateCurrentViewer();
}

void TIGLCreatorDocument::drawFuselageProfiles()
{
    displayedShapeNames = app->getScene()->GetShapeManager().GetDisplayedShapeNames();
    removeAirfoil();
    QString fuselageProfile = dlgGetFuselageProfileSelection();
    if (fuselageProfile == "") {
        return;
    }

    START_COMMAND()
    app->getScene()->deleteAllObjects();

    tigl::CCPACSFuselageProfile& profile = GetConfiguration().GetFuselageProfile(fuselageProfile.toStdString());
    TopoDS_Wire wire                     = profile.GetWire();
    auto wireObj = app->getScene()->displayShape(wire, true, getDefaultShapeColor());
    app->getScene()->GetShapeManager().addObject(std::string("airfoil"), wireObj);

    if (profile.GetPointList_choice1()) {
        const std::vector<tigl::CTiglPoint>& points = profile.GetPointList_choice1()->AsVector();
        if (points.size() < 15) {
            for (unsigned int i = 0; i < points.size(); ++i) {
                const tigl::CTiglPoint& p = points.at(i);
                std::stringstream str;
                str << i << ": (" << p.x << ", " << p.y << ", " << p.z << ")";
                gp_Pnt pnt = p.Get_gp_Pnt();
                app->getScene()->displayPoint(pnt, str.str().c_str(), Standard_False, 0., 0., 0., 6.);
            }
        }
        else {
            for (double zeta = 0.0; zeta <= 1.0; zeta += 0.1) {
                try {
                    gp_Pnt wirePoint = profile.GetPoint(zeta);
                    std::ostringstream text;
                    text << "PT(" << zeta << ")";
                    app->getScene()->displayPoint(wirePoint, const_cast<char*>(text.str().c_str()), Standard_False, 0.0,
                                                  0.0, 0.0, 2.0);
                    text.str("");
                }
                catch (tigl::CTiglError& ex) {
                    displayError(ex.what());
                }
                catch (const Standard_Failure& err) {
                    displayError(err.GetMessageString());
                }
                catch (...) {
                    displayError("Unknown error.");
                }
            }
        }
    }
    app->getViewer()->viewFront();
    app->getViewer()->fitAll();
}

void TIGLCreatorDocument::drawFuselageGuideCurves(const QString& Uid)
{
    removeAirfoil();
    QString fuselageUid = dlgGetFuselageSelection(Uid);
    if (fuselageUid == "") {
        return;
    }

    START_COMMAND()
    const auto& fuselage               = GetConfiguration().GetFuselage(fuselageUid.toStdString());
    const TopoDS_Compound& guideCurves = fuselage.GetSegments().GetGuideCurveWires();

    TopoDS_Iterator anIter(guideCurves);
    if (!anIter.More()) {
        displayError("There are no guide curves defined for this fuselage.", "Cannot compute guide curves.");
        return;
    }

    for (; anIter.More(); anIter.Next()) {
        const TopoDS_Shape& wire = anIter.Value();
        app->getScene()->displayShape(wire, Standard_False, Quantity_NOC_RED);
    }

    //display guide curve points (TODO: these points are not sorted and
    // there are probably duplicates)
    const std::vector<gp_Pnt>& points = fuselage.GetGuideCurvePoints();
    for (const auto& point : points) {
        app->getScene()->displayPoint(point, "", Standard_False, 0, 0, 0, 1.);
    }

    app->getScene()->getContext()->UpdateCurrentViewer();
}

void TIGLCreatorDocument::drawWing(const QString& Uid, bool drawFlaps)
{
    removeAirfoil();
    QString wingUid = dlgGetWingSelection(Uid);

    tigl::CCPACSWing& wing = GetConfiguration().GetWing(wingUid.toStdString());
    wing.SetBuildFlaps(drawFlaps);
    auto objects = app->getScene()->GetShapeManager().GetIObjectsFromShapeName(wingUid.toStdString());
    for (auto& obj : objects) {
        app->getScene()->GetShapeManager().removeObject(obj);
        app->getScene()->getContext()->Remove(obj, Standard_False);
    }
    removeWingFlaps(wingUid);
    drawComponentByUID(wingUid);
    
    app->getScene()->updateViewer();
}

void TIGLCreatorDocument::drawWingFlaps(const QString& Uid)
{
    removeAirfoil();
    QString wingUid = dlgGetWingSelection(Uid);

    try {
        tigl::CCPACSWing& wing = GetConfiguration().GetWing(wingUid.toStdString());
        START_COMMAND()
        if (drawWingFlaps(wing)) {
            m_flapsDialog->setWing(wing.GetUID());
            m_flapsDialog->show();
            m_flapsDialog->raise();
            m_flapsDialog->activateWindow();

            disconnect(m_flapsDialog, &QDialog::finished, this, nullptr);
            connect(m_flapsDialog, &QDialog::finished, this, [this, wingUid](int) {
                drawWing(wingUid, true);
            });
        }
    }
    catch (tigl::CTiglError& ex) {
        displayError(ex.what(), "Error");
    }
    catch (const Standard_Failure& err) {
        displayError(err.GetMessageString(), "Error");
    }
    catch (...) {
        displayError("Unknown error.", "Error");
    }
}

bool TIGLCreatorDocument::drawWingFlaps(tigl::CCPACSWing& wing)
{
    try {
        if (!wing.GetComponentSegments()) {
            displayError(QString("The wing %1 does not have any control surfaces.").arg(wing.GetUID().c_str()),
                         "Error");
            return false;
        }

        size_t n_flaps = 0;
        for (auto& pcs : wing.GetComponentSegments()->GetComponentSegments()) {
            if (!pcs->GetControlSurfaces() || pcs->GetControlSurfaces()->ControlSurfaceCount() == 0) {
                continue;
            }
            n_flaps += pcs->GetControlSurfaces()->ControlSurfaceCount();
        }

        if (n_flaps == 0) {
            displayError(QString("The wing '%1' does not have any control surfaces.").arg(wing.GetUID().c_str()),
                         "Error");
            return false;
        }

        removeWing(QString::fromStdString(wing.GetUID()));

        auto shape = app->getScene()->displayShape(wing.GetLoftWithCutouts(), true, getDefaultShapeColor());
        app->getScene()->GetShapeManager().addObject(wing.GetUID(), shape);

        PNamedShape loftNamed(new CNamedShape(wing.GetLoftWithCutouts(), wing.GetUID().c_str()));
        PNamedShape mirroredLoft = wing.GetMirroredLoft(loftNamed);
        if (mirroredLoft) {
            auto shape = app->getScene()->displayShape(mirroredLoft, true, getDefaultShapeSymmetryColor());
            app->getScene()->GetShapeManager().addObject(wing.GetUID(), shape);
        }

        for (auto& pcs : wing.GetComponentSegments()->GetComponentSegments()) {
            if (!pcs->GetControlSurfaces() || pcs->GetControlSurfaces()->ControlSurfaceCount() == 0) {
                continue;
            }

            if (auto& teds = pcs->GetControlSurfaces()->GetTrailingEdgeDevices()) {
                for (auto& ted : teds->GetTrailingEdgeDevices()) {
                    auto objs = app->getScene()->GetShapeManager().GetIObjectsFromShapeName(ted->GetUID());
                    // remove old wireframe flap shapes
                    for (auto& obj : objs) {
                        app->getScene()->getContext()->Remove(obj, Standard_True);
                        app->getScene()->GetShapeManager().removeObject(obj);
                    }
                    drawWingFlap(ted->GetUID().c_str());


                }
            }

            if (auto& leds = pcs->GetControlSurfaces()->GetLeadingEdgeDevices()) {
                for (auto& led : leds->GetLeadingEdgeDevices()) {
                    auto objs = app->getScene()->GetShapeManager().GetIObjectsFromShapeName(led->GetUID());
                    // remove old wireframe flap shapes
                    for (auto& obj : objs) {
                        app->getScene()->getContext()->Remove(obj, Standard_True);
                        app->getScene()->GetShapeManager().removeObject(obj);
                    }
                    drawWingFlap(led->GetUID().c_str());
                }
            }

            if (auto& spoilers = pcs->GetControlSurfaces()->GetSpoilers()) {
                for (auto& spoiler : spoilers->GetSpoilers()) {
                    auto objs = app->getScene()->GetShapeManager().GetIObjectsFromShapeName(spoiler->GetUID());
                    // remove old wireframe flap shapes
                    for (auto& obj : objs) {
                        app->getScene()->getContext()->Remove(obj, Standard_True);
                        app->getScene()->GetShapeManager().removeObject(obj);
                    }
                    drawWingFlap(spoiler->GetUID().c_str());
                }
            }
        }
        app->getScene()->updateViewer();
    }

    catch (tigl::CTiglError& ex) {
        displayError(ex.what(), "Error");
        return false;
    }
    catch (const Standard_Failure& err) {
        displayError(err.GetMessageString(), "Error");
        return false;
    }
    catch (...) {
        displayError("Unknown error.", "Error");
        return false;
    }

    return true;
}

void TIGLCreatorDocument::drawFlapsOverlay()
{
    removeAirfoil();

    std::vector<TiglGeometricComponentType> shapesToDraw;
    shapesToDraw.push_back(TIGL_COMPONENT_CONTROL_SURFACE_DEVICE);

    try {

            tigl::CTiglUIDManager& uidMgr = GetConfiguration().GetUIDManager();

            const tigl::ShapeContainerType& container = uidMgr.GetShapeContainer();

            for (const auto& it : container) {
                tigl::ITiglGeometricComponent* component = it.second;

                if (!component) {
                    continue;
                }

                if (std::find(shapesToDraw.begin(), shapesToDraw.end(), component->GetComponentType()) !=
                    shapesToDraw.end()) {
                    drawComponentByUID(component->GetDefaultedUID().c_str());
                }
            }
        }
    catch (tigl::CTiglError& err) {
        displayError(err.what());
    }
    catch (const Standard_Failure& err) {
        displayError(err.GetMessageString());
    }
    catch (...) {
        displayError("Unknown error.");
    }
}




void TIGLCreatorDocument::drawWingFlap(const QString& uid)
{
    try {
        tigl::CTiglUIDManager::TypedPtr obj = GetConfiguration().GetUIDManager().ResolveObject(uid.toStdString());

        if (*obj.type == typeid(tigl::CCPACSTrailingEdgeDevice)) {
            auto* ted = static_cast<tigl::CCPACSTrailingEdgeDevice*>(obj.ptr);
            app->getScene()->displayShape(ted->GetLoft(), false, Quantity_NOC_GREEN);

            // if flap has mirrored loft, display it too (not mirrored), to later update its transform and then mirror it
            PNamedShape mirrored_loft = ted->GetMirroredLoft();
            if (mirrored_loft) { 
                PNamedShape mirror_named(new CNamedShape(ted->GetLoft()->Shape(), (ted->GetUID() + ":mirrored").c_str()));
                auto mirror_shape = app->getScene()->displayShape(mirror_named, false, Quantity_NOC_GREEN);
                app->getScene()->GetShapeManager().addObject(ted->GetUID(), mirror_shape);
            }
            updateFlapTransform(ted->GetUID());

        }

        else if (*obj.type == typeid(tigl::CCPACSLeadingEdgeDevice)) {
            auto* led = static_cast<tigl::CCPACSLeadingEdgeDevice*>(obj.ptr);
            app->getScene()->displayShape(led->GetLoft(), false, Quantity_NOC_GREEN);

             // if flap has mirrored loft, display it too (not mirrored), to later update its transform and then mirror it
            PNamedShape mirrored_loft = led->GetMirroredLoft();
            if (mirrored_loft) { 
                PNamedShape mirror_named(new CNamedShape(led->GetLoft()->Shape(), (led->GetUID() + ":mirrored").c_str()));
                auto mirror_shape = app->getScene()->displayShape(mirror_named, false, Quantity_NOC_GREEN);
                app->getScene()->GetShapeManager().addObject(led->GetUID(), mirror_shape);

            }
            updateFlapTransform(led->GetUID());
        }

        else if (*obj.type == typeid(tigl::CCPACSSpoiler)) {
            auto* spoiler = static_cast<tigl::CCPACSSpoiler*>(obj.ptr);
            app->getScene()->displayShape(spoiler->GetLoft(), false, Quantity_NOC_GREEN);

            // if the spoiler has a mirrored loft, display it too (not mirrored), to later update its transform and then mirror it
            PNamedShape mirrored_loft = spoiler->GetMirroredLoft();
            if (mirrored_loft) {
                PNamedShape mirror_named(new CNamedShape(spoiler->GetLoft()->Shape(), (spoiler->GetUID() + ":mirrored").c_str()));
                auto mirror_shape = app->getScene()->displayShape(mirror_named, false, Quantity_NOC_GREEN);
                app->getScene()->GetShapeManager().addObject(spoiler->GetUID(), mirror_shape);
            }
            updateFlapTransform(spoiler->GetUID());
        }
    }
    catch (const tigl::CTiglError& ex) {
        displayError(ex.what(), "Error");
    }
    catch (const Standard_Failure& err) {
        displayError(err.GetMessageString(), "Error");
    }
    catch (...) {
        displayError("Unknown error.", "Error");
    }
}

void TIGLCreatorDocument::updateFlapTransform(const std::string& controlUID)
{
    tigl::CTiglUIDManager::TypedPtr obj = GetConfiguration().GetUIDManager().ResolveObject(controlUID);

    gp_Trsf trsf;
    IObjectList flaps;
    IObjectList mflaps;

    if (*obj.type == typeid(tigl::CCPACSTrailingEdgeDevice)) {
        auto* controlSurfaceDevice = static_cast<tigl::CCPACSTrailingEdgeDevice*>(obj.ptr);
        try {
            trsf = controlSurfaceDevice->GetFlapTransform();

            flaps =
                app->getScene()->GetShapeManager().GetIObjectsFromShapeName(controlSurfaceDevice->GetUID());
            mflaps =
                app->getScene()->GetShapeManager().GetIObjectsFromShapeName(controlSurfaceDevice->GetUID()+":mirrored");
        }
        catch (...) {
            displayError(QString("Error computing control surface device '%1'").arg(controlUID.c_str()),
                         QString("Error"));
        }
    }

    else if (*obj.type == typeid(tigl::CCPACSLeadingEdgeDevice)) {
        auto* controlSurfaceDevice = static_cast<tigl::CCPACSLeadingEdgeDevice*>(obj.ptr);
        try {
            trsf = controlSurfaceDevice->GetFlapTransform();

            flaps =
                app->getScene()->GetShapeManager().GetIObjectsFromShapeName(controlSurfaceDevice->GetUID());
            mflaps =
                app->getScene()->GetShapeManager().GetIObjectsFromShapeName(controlSurfaceDevice->GetUID()+":mirrored");
        }
        catch (...) {
            displayError(QString("Error computing control surface device '%1'").arg(controlUID.c_str()),
            QString("Error"));
        }
    }

    else if (*obj.type == typeid(tigl::CCPACSSpoiler)) {
        auto* controlSurfaceDevice = static_cast<tigl::CCPACSSpoiler*>(obj.ptr);
        try {
            trsf = controlSurfaceDevice->GetFlapTransform();

            flaps =
                app->getScene()->GetShapeManager().GetIObjectsFromShapeName(controlSurfaceDevice->GetUID());
            mflaps =
                app->getScene()->GetShapeManager().GetIObjectsFromShapeName(controlSurfaceDevice->GetUID()+":mirrored");
        }
        catch (...) {
            displayError(QString("Error computing control surface device '%1'").arg(controlUID.c_str()),
            QString("Error"));
        }
    }

    for (const auto& flap : flaps) {
        app->getScene()->getContext()->SetLocation(flap, trsf);
    }

    for (const auto& mflap : mflaps) {
        // apply mirroring on transformed flap 
        tigl::ITiglGeometricComponent& component = GetConfiguration().GetUIDManager().GetGeometricComponent(controlUID);
        auto* geometricComp = dynamic_cast<tigl::CTiglAbstractGeometricComponent*>(&component);
        if (geometricComp) {
            TiglSymmetryAxis sym = geometricComp->GetSymmetryAxis();
            if (sym != TIGL_NO_SYMMETRY) {
                gp_Trsf mirror_trsf;
                tigl::CTiglTransformation trafo(trsf);
                if (sym == TIGL_X_Z_PLANE) {
                    mirror_trsf.SetMirror(gp_Ax2(gp_Pnt(0, 0, 0), gp_Dir(0, 1, 0)));
                }
                else if (sym == TIGL_X_Y_PLANE) {
                    mirror_trsf.SetMirror(gp_Ax2(gp_Pnt(0, 0, 0), gp_Dir(0, 0, 1)));
                }
                else if (sym == TIGL_Y_Z_PLANE) {
                    mirror_trsf.SetMirror(gp_Ax2(gp_Pnt(0, 0, 0), gp_Dir(1, 0, 0)));
                }

                app->getScene()->getContext()->SetLocation(mflap, mirror_trsf * trsf);
                
            }
        }
    }

    app->getViewer()->update();
}

void TIGLCreatorDocument::removeWing(const QString& Uid)
{
    tigl::CCPACSWing& wing = GetConfiguration().GetWing(Uid.toStdString());

    auto objects = app->getScene()->GetShapeManager().GetIObjectsFromShapeName(wing.GetUID());
    for (auto& obj : objects) {
        app->getScene()->getContext()->Remove(obj, Standard_False);
        app->getScene()->GetShapeManager().removeObject(obj);
    }
}

void TIGLCreatorDocument::removeWingFlaps(const QString& Uid)
{
    tigl::CCPACSWing& wing = GetConfiguration().GetWing(Uid.toStdString());

    for (int j = 1; j <= wing.GetComponentSegmentCount(); ++j) {
        tigl::CCPACSWingComponentSegment& cs = wing.GetComponentSegment(j);

        if (!cs.GetControlSurfaces()) {
            continue;
        }
        if (cs.GetControlSurfaces()->ControlSurfaceCount() == 0) {
            continue;
        }

        if (auto& teds = cs.GetControlSurfaces()->GetTrailingEdgeDevices()) {
            for (auto& ted : teds->GetTrailingEdgeDevices()) {
                auto objs = app->getScene()->GetShapeManager().GetIObjectsFromShapeName(ted->GetUID());
                // remove flap shapes
                for (auto& obj : objs) {
                    app->getScene()->getContext()->Remove(obj, Standard_True);
                    app->getScene()->GetShapeManager().removeObject(obj);
                }
            }
        }   
        if (auto& leds = cs.GetControlSurfaces()->GetLeadingEdgeDevices()) {
            for (auto& led : leds->GetLeadingEdgeDevices()) {
                auto objs = app->getScene()->GetShapeManager().GetIObjectsFromShapeName(led->GetUID());
                // remove flap shapes
                for (auto& obj : objs) {
                    app->getScene()->getContext()->Remove(obj, Standard_True);
                    app->getScene()->GetShapeManager().removeObject(obj);
                }
            }
        }   
        if (auto& spoilers = cs.GetControlSurfaces()->GetSpoilers()) {
            for (auto& spoiler : spoilers->GetSpoilers()) {
                auto objs = app->getScene()->GetShapeManager().GetIObjectsFromShapeName(spoiler->GetUID());
                // remove spoiler shapes
                for (auto& obj : objs) {
                    app->getScene()->getContext()->Remove(obj, Standard_True);
                    app->getScene()->GetShapeManager().removeObject(obj);
                }
            }
        }
    }
}

void TIGLCreatorDocument::removeFuselage(const QString& Uid)
                {
                    tigl::CCPACSFuselage& fuselage = GetConfiguration().GetFuselage(Uid.toStdString());
                
                    auto objects = app->getScene()->GetShapeManager().GetIObjectsFromShapeName(fuselage.GetUID());
                    for (auto& obj : objects) {
                        app->getScene()->getContext()->Remove(obj, Standard_False);
                        app->getScene()->GetShapeManager().removeObject(obj);
                    }
                }

void TIGLCreatorDocument::drawFuselage(const QString& Uid)
{
    removeAirfoil();
    QString fuselageUid = dlgGetFuselageSelection(Uid);
    if (fuselageUid == "") {
        return;
    }

    START_COMMAND()
    auto& fuselage = GetConfiguration().GetFuselage(fuselageUid.toStdString());

    removeFuselage(fuselageUid);

    for (int i = 1; i <= fuselage.GetSegmentCount(); i++) {
        // Draw segment loft
        auto& segment = (tigl::CCPACSFuselageSegment&)fuselage.GetSegment(i);
        app->getScene()->displayShape(segment.GetLoft(), true, getDefaultShapeColor());
    }
}

void TIGLCreatorDocument::drawWingTriangulation(const QString& Uid)
{
    removeAirfoil();
    QString wingUid = dlgGetWingSelection(Uid);
    try {
        tigl::CCPACSWing& wing = GetConfiguration().GetWing(wingUid.toStdString());
        drawWingTriangulation(wing);
    }
    catch (tigl::CTiglError& ex) {
        displayError(ex.what());
    }
    catch (const Standard_Failure& err) {
        displayError(err.GetMessageString());
    }
    catch (...) {
        displayError("Unknown error.");
    }
}

void TIGLCreatorDocument::drawFuselageTriangulation(const QString& Uid)
{
    removeAirfoil();
    QString fuselageUid = dlgGetFuselageSelection(Uid);
    if (fuselageUid == "") {
        return;
    }

    START_COMMAND()
    auto& fuselage = GetConfiguration().GetFuselage(fuselageUid.toStdString());

    //clear screen
    removeFuselage(fuselageUid);
    const TopoDS_Shape& fusedFuselage = fuselage.GetLoft()->Shape();

    TopoDS_Compound triangulation;
    createShapeTriangulation(fusedFuselage, triangulation);

    auto shape = app->getScene()->displayShape(triangulation, true, getDefaultShapeColor());
    app->getScene()->GetShapeManager().addObject(fuselageUid.toStdString(), shape);
}

void TIGLCreatorDocument::drawWingSamplePoints(const QString& Uid)
{
    removeAirfoil();
    QString wingUid = dlgGetWingSelection(Uid);
    try {
        tigl::CCPACSWing& wing = GetConfiguration().GetWing(wingUid.toStdString());
        drawWingSamplePoints(wing);
    }
    catch (tigl::CTiglError& ex) {
        displayError(ex.what());
    }
    catch (const Standard_Failure& err) {
        displayError(err.GetMessageString());
    }
    catch (...) {
        displayError("Unknown error.");
    }
}

void TIGLCreatorDocument::drawFuselageSamplePoints(const QString& Uid)
{
    removeAirfoil();
    QString fuselageUid = dlgGetFuselageSelection(Uid);
    if (fuselageUid == "") {
        return;
    }

    START_COMMAND()
    auto& fuselage = GetConfiguration().GetFuselage(fuselageUid.toStdString());

    for (int segmentIndex = 1; segmentIndex <= fuselage.GetSegmentCount(); segmentIndex++) {

        // Draw some points on the fuselage segment
        for (double eta = 0.0; eta <= 1.0; eta += 0.25) {
            for (double zeta = 0.0; zeta <= 1.0; zeta += 0.1) {
                double x, y, z;
                tiglFuselageGetPoint(m_cpacsHandle,
                                     1, // TODO: we need to implement that function to use UID instead of index!
                                     segmentIndex, eta, zeta, &x, &y, &z);

                auto points = app->getScene()->displayPoint(gp_Pnt(x, y, z), "", false, 0, 0, 0, 1.0);
                app->getScene()->GetShapeManager().addObject(fuselageUid.toStdString(), points);
            }
        }
    }
    app->getScene()->updateViewer();
}

void TIGLCreatorDocument::drawFuselageSamplePointsAngle(const QString& Uid)
{
    removeAirfoil();
    QString fuselageUid = dlgGetFuselageSelection(Uid);
    if (fuselageUid == "") {
        return;
    }

    // ask user defined angle
    bool ok = false;
    double angle =
        QInputDialog::getDouble(nullptr, tr("Choose angle"), tr("Angle [degree]:"), 45., -360., 360., 1, &ok);
    if (!ok) {
        return;
    }

    START_COMMAND()
    int fuselageIndex = static_cast<int>(GetConfiguration().GetFuselageIndex(fuselageUid.toStdString()));
    double x, y, z;

    removeFuselage(fuselageUid);
    auto& fuselage = GetConfiguration().GetFuselage(fuselageIndex);

    // Draw the fuselage
    for (int i = 1; i <= fuselage.GetSegmentCount(); i++) {
        auto& segment = (tigl::CCPACSFuselageSegment&)fuselage.GetSegment(i);

        app->getScene()->displayShape(segment.GetLoft(), true, getDefaultShapeColor());

        // Display the intersection point
        tiglFuselageGetPointAngle(m_cpacsHandle, fuselageIndex, i, 0.5, angle, &x, &y, &z);

        auto points = app->getScene()->displayPoint(gp_Pnt(x, y, z), "", Standard_False, 0., 0., 0., 1.);
        app->getScene()->GetShapeManager().addObject(fuselageUid.toStdString(), points);
    }
    app->getScene()->updateViewer();
}

void TIGLCreatorDocument::drawAllFuselagesAndWingsSurfacePoints()
{
    START_COMMAND()
    app->getScene()->deleteAllObjects();

    // Draw all wings
    for (int wingIndex = 1; wingIndex <= GetConfiguration().GetWingCount(); wingIndex++) {
        tigl::CCPACSWing& wing = GetConfiguration().GetWing(wingIndex);
        if (wing.IsRotorBlade()) {
            continue;
        }

        app->getScene()->displayShape(wing.GetLoft(), true, getDefaultShapeColor());

        for (int segmentIndex = 1; segmentIndex <= wing.GetSegmentCount(); segmentIndex++) {
            for (double eta = 0.0; eta <= 1.0; eta += 0.1) {
                for (double xsi = 0.0; xsi <= 1.0; xsi += 0.1) {
                    double x, y, z;
                    tiglWingGetUpperPoint(m_cpacsHandle, wingIndex, segmentIndex, eta, xsi, &x, &y, &z);

                    app->getScene()->displayPoint(gp_Pnt(x, y, z), "", Standard_False, 0, 0, 0, 1.);

                    tiglWingGetLowerPoint(m_cpacsHandle, wingIndex, segmentIndex, eta, xsi, &x, &y, &z);

                    app->getScene()->displayPoint(gp_Pnt(x, y, z), "", Standard_False, 0, 0, 0, 1.);
                }
            }
        }
    }
    app->getScene()->updateViewer();

    // Draw all fuselages
    for (int fuselageIndex = 1; fuselageIndex <= GetConfiguration().GetFuselageCount(); fuselageIndex++) {
        auto& fuselage = GetConfiguration().GetFuselage(fuselageIndex);

        app->getScene()->displayShape(fuselage.GetLoft(), true, getDefaultShapeColor());

        for (int segmentIndex = 1; segmentIndex <= fuselage.GetSegmentCount(); segmentIndex++) {
            // Draw some points on the fuselage segment
            for (double eta = 0.0; eta <= 1.0; eta += 0.25) {
                for (double zeta = 0.0; zeta <= 1.0; zeta += 0.1) {
                    double x, y, z;
                    tiglFuselageGetPoint(m_cpacsHandle, fuselageIndex, segmentIndex, eta, zeta, &x, &y, &z);

                    app->getScene()->displayPoint(gp_Pnt(x, y, z), "", Standard_False, 0, 0, 0, 1.);
                }
            }
        }
    }
    app->getScene()->updateViewer();
}


// -----------------------
// Export Functions
// -----------------------
void TIGLCreatorDocument::exportAsIges()
{
    QString fileName;

    TIGLCreatorInputOutput writer;

    writeToStatusBar(tr("Saving as IGES file with TIGL..."));

    fileName = QFileDialog::getSaveFileName(app, tr("Save as..."), myLastFolder, tr("Export IGES(*.igs)"));

    if (!fileName.isEmpty()) {
        START_COMMAND()
        TiglReturnCode err = tiglExportIGES(m_cpacsHandle, qstringToCstring(fileName));
        if (err != TIGL_SUCCESS) {
            displayTiglError("Error in function <u>tiglExportIGES</u>", err);
        }
    }
}

void TIGLCreatorDocument::exportFusedAsIges()
{
    QString fileName;
    QString fileType;

    TIGLCreatorInputOutput writer;

    writeToStatusBar(tr("Saving fused model as IGES file with TIGL..."));

    fileName = QFileDialog::getSaveFileName(app, tr("Save as..."), myLastFolder, tr("Export IGES(*.igs)"));

    if (!fileName.isEmpty()) {
        START_COMMAND()
        TiglReturnCode err = tiglExportFusedWingFuselageIGES(m_cpacsHandle, qstringToCstring(fileName));
        if (err != TIGL_SUCCESS) {
            displayTiglError("Error in function <u>tiglExportFusedWingFuselageIGES</u>.", err);
        }
    }
}

void TIGLCreatorDocument::exportAsStep()
{
    QString fileName;

    TIGLCreatorInputOutput writer;

    writeToStatusBar(tr("Saving as STEP file with TIGL..."));

    fileName = QFileDialog::getSaveFileName(app, tr("Save as..."), myLastFolder, tr("Export STEP(*.stp *.step)"));

    if (!fileName.isEmpty()) {
        START_COMMAND()
        TiglReturnCode err = tiglExportSTEP(m_cpacsHandle, qstringToCstring(fileName));
        if (err != TIGL_SUCCESS) {
            displayTiglError("Error in function <u>tiglExportSTEP</u>.", err);
        }
    }
}

void TIGLCreatorDocument::exportAsStepFused()
{
    QString fileName;

    writeToStatusBar(tr("Saving as STEP file with TIGL. This can take a while. Please wait..."));

    fileName = QFileDialog::getSaveFileName(app, tr("Save as..."), myLastFolder, tr("Export STEP(*.stp *.step)"));

    if (!fileName.isEmpty()) {
        START_COMMAND()
        TiglReturnCode err = tiglExportFusedSTEP(m_cpacsHandle, qstringToCstring(fileName));
        if (err != TIGL_SUCCESS) {
            displayTiglError("Error in function <u>tiglExportFusedSTEP</u>.", err);
        }
    }
}

void TIGLCreatorDocument::exportMeshedWingSTL()
{
    QString fileName;

    QString wingUid = dlgGetWingOrRotorBladeSelection();
    if (wingUid == "") {
        return;
    }

    writeToStatusBar(tr("Saving meshed Wing as STL file with TIGL..."));

    fileName = QFileDialog::getSaveFileName(app, tr("Save as..."), myLastFolder, tr("Export STL(*.stl)"));

    if (!fileName.isEmpty()) {
        START_COMMAND()
        tigl::CCPACSWing& wing = GetConfiguration().GetWing(qstringToCstring(wingUid));
        double deflection      = wing.GetWingspan() / 2. * TIGLCreatorSettings::Instance().triangulationAccuracy();
        TiglReturnCode err     = tiglExportMeshedWingSTLByUID(m_cpacsHandle, qstringToCstring(wingUid),
                                                              qstringToCstring(fileName), deflection);
        if (err != TIGL_SUCCESS) {
            displayTiglError("Error in function <u>tiglExportMeshedWingSTLByUID</u>.", err);
        }
    }
}

void TIGLCreatorDocument::exportMeshedFuselageSTL()
{
    QString fileName;

    QString fuselageUid = dlgGetFuselageSelection("");
    if (fuselageUid == "") {
        return;
    }

    writeToStatusBar(tr("Saving meshed Fuselage as STL file with TIGL..."));

    fileName = QFileDialog::getSaveFileName(app, tr("Save as..."), myLastFolder, tr("Export STL(*.stl)"));

    if (!fileName.isEmpty()) {
        START_COMMAND()
        TiglReturnCode err =
            tiglExportMeshedFuselageSTLByUID(m_cpacsHandle, qstringToCstring(fuselageUid), qstringToCstring(fileName),
                                             TIGLCreatorSettings::Instance().triangulationAccuracy());
        if (err != TIGL_SUCCESS) {
            displayTiglError("Error in function <u>tiglExportMeshedFuselageSTLByUID</u>.", err);
        }
    }
}

void TIGLCreatorDocument::exportMeshedConfigSTL()
{
    QString fileName;

    writeToStatusBar(tr("Saving meshed Configuration as STL file with TIGL..."));

    fileName = QFileDialog::getSaveFileName(app, tr("Save as..."), myLastFolder, tr("Export STL(*.stl)"));

    if (!fileName.isEmpty()) {
        START_COMMAND()
        TiglReturnCode err = tiglExportMeshedGeometrySTL(m_cpacsHandle, qstringToCstring(fileName),
                                                         TIGLCreatorSettings::Instance().triangulationAccuracy());
        if (err != TIGL_SUCCESS) {
            displayTiglError("Error in function <u>tiglExportMeshedGeometrySTL</u>.", err);
        }
    }
}

void TIGLCreatorDocument::exportMeshedWingVTK()
{
    QString fileName;

    QString wingUid = dlgGetWingOrRotorBladeSelection();
    if (wingUid == "") {
        return;
    }

    writeToStatusBar(tr("Saving meshed Wing as VTK file with TIGL..."));

    fileName = QFileDialog::getSaveFileName(app, tr("Save as..."), myLastFolder, tr("Export VTK(*.vtp)"));

    if (fileName.isEmpty()) {
        return;
    }

    double deflection = 1.0;
    if (1) {
        START_COMMAND()
        tigl::CCPACSWing& wing = GetConfiguration().GetWing(qstringToCstring(wingUid));
        deflection             = wing.GetWingspan() / 2. * TIGLCreatorSettings::Instance().triangulationAccuracy();
    }

    TIGLCreatorVTKExportDialog settings(app);
    settings.setDeflection(deflection);
    settings.exec();

    if (1) {
        START_COMMAND()
        TiglReturnCode err = tiglExportMeshedWingVTKByUID(m_cpacsHandle, wingUid.toStdString().c_str(),
                                                          qstringToCstring(fileName), settings.getDeflection());
        if (err != TIGL_SUCCESS) {
            displayTiglError("Error in function <u>tiglExportMeshedWingVTKByUID</u>.", err);
        }
    }
}

void TIGLCreatorDocument::exportMeshedWingVTKsimple()
{
    QString fileName;
    TIGLCreatorInputOutput writer;

    QString wingUid = dlgGetWingOrRotorBladeSelection();
    if (wingUid == "") {
        return;
    }

    writeToStatusBar(tr("Saving meshed Wing as simple VTK file with TIGL..."));

    fileName = QFileDialog::getSaveFileName(app, tr("Save as..."), myLastFolder, tr("Export VTK(*.vtp)"));

    if (fileName.isEmpty()) {
        return;
    }

    double deflection = 1.0;
    if (1) {
        START_COMMAND()
        tigl::CCPACSWing& wing = GetConfiguration().GetWing(qstringToCstring(wingUid));
        deflection             = wing.GetWingspan() / 2. * TIGLCreatorSettings::Instance().triangulationAccuracy();
    }

    TIGLCreatorVTKExportDialog settings(app);
    settings.setDeflection(deflection);
    settings.exec();

    if (1) {
        START_COMMAND()
        TiglReturnCode err = tiglExportMeshedWingVTKSimpleByUID(m_cpacsHandle, qstringToCstring(wingUid),
                                                                qstringToCstring(fileName), deflection);
        if (err != TIGL_SUCCESS) {
            displayTiglError("Error in function <u>tiglExportMeshedWingVTKSimpleByUID</u>.", err);
        }
    }
}

void TIGLCreatorDocument::exportWingCollada()
{
    QString fileName;

    QString wingUid = dlgGetWingOrRotorBladeSelection();
    if (wingUid == "") {
        return;
    }

    writeToStatusBar(tr("Saving meshed Wing as Collada file with TIGL..."));

    fileName = QFileDialog::getSaveFileName(app, tr("Save as..."), myLastFolder, tr("Export Collada(*.dae)"));

    if (!fileName.isEmpty()) {
        START_COMMAND()
        tigl::CCPACSWing& wing = GetConfiguration().GetWing(qstringToCstring(wingUid));
        double deflection      = wing.GetWingspan() / 2. * TIGLCreatorSettings::Instance().triangulationAccuracy();

        TiglReturnCode err = tiglExportWingColladaByUID(m_cpacsHandle, wingUid.toStdString().c_str(),
                                                        qstringToCstring(fileName), deflection);
        if (err != TIGL_SUCCESS) {
            displayTiglError("Error in function <u>tiglExportWingColladaByUID</u>.", err);
        }
    }
}

void TIGLCreatorDocument::exportFuselageCollada()
{
    QString fileName;

    QString fuselageUid = dlgGetFuselageSelection("");

    writeToStatusBar(tr("Saving meshed Fuselage as Collada file with TIGL..."));

    fileName = QFileDialog::getSaveFileName(app, tr("Save as..."), myLastFolder, tr("Export Collada(*.dae)"));

    if (!fileName.isEmpty()) {
        START_COMMAND()
        double deflection =
            GetConfiguration().GetAirplaneLength() * TIGLCreatorSettings::Instance().triangulationAccuracy();
        TiglReturnCode err = tiglExportFuselageColladaByUID(m_cpacsHandle, qstringToCstring(fuselageUid),
                                                            qstringToCstring(fileName), deflection);
        if (err != TIGL_SUCCESS) {
            displayTiglError("Error in function <u>tiglExportFuselageColladaByUID</u>.", err);
        }
    }
}

void TIGLCreatorDocument::exportConfigCollada()
{
    QString fileName = QFileDialog::getSaveFileName(app, tr("Save as..."), myLastFolder, tr("Export Collada(*.dae)"));
    if (!fileName.isEmpty()) {
        START_COMMAND()
        TIGLCreatorSettings& settings = TIGLCreatorSettings::Instance();
        double relDeflect             = settings.triangulationAccuracy();
        tigl::TriangulatedExportOptions options(relDeflect);

        tigl::CTiglExportCollada exporter;
        tigl::CCPACSConfiguration& config = GetConfiguration();
        bool okay                         = exporter.AddConfiguration(config, options);

        writeToStatusBar(tr("Meshing and writing COLLADA file ") + fileName + ".");
        okay = exporter.Write(fileName.toStdString()) && okay;
        writeToStatusBar("");
        if (!okay) {
            displayError(QString("Error while exporting to COLLADA."), "TIGL Error");
        }
    }
}

void TIGLCreatorDocument::exportMeshedFuselageVTK()
{
    QString fileName;

    QString wingUid = dlgGetFuselageSelection("");
    if (wingUid == "") {
        return;
    }

    fileName = QFileDialog::getSaveFileName(app, tr("Save as..."), myLastFolder, tr("Export VTK(*.vtp)"));

    if (fileName.isEmpty()) {
        return;
    }

    double deflection = 1.0;
    if (1) {
        START_COMMAND()
        deflection = GetConfiguration().GetAirplaneLength() * TIGLCreatorSettings::Instance().triangulationAccuracy();
    }

    TIGLCreatorVTKExportDialog settings(app);
    settings.setDeflection(deflection);

    if (settings.exec()) {
        writeToStatusBar(tr("Saving meshed Fuselage as VTK file with TIGL..."));
        START_COMMAND()
        TiglReturnCode err = tiglExportMeshedFuselageVTKByUID(m_cpacsHandle, wingUid.toStdString().c_str(),
                                                              qstringToCstring(fileName), settings.getDeflection());
        if (err != TIGL_SUCCESS) {
            displayTiglError("Error in function <u>tiglExportMeshedFuselageVTKByUID</u>.", err);
        }
    }
}

void TIGLCreatorDocument::exportMeshedConfigVTK()
{
    QString fileName;
    fileName = QFileDialog::getSaveFileName(app, tr("Save as..."), myLastFolder, tr("Export VTK(*.vtp)"));

    if (fileName.isEmpty()) {
        return;
    }

    double deflection = 1.0;
    if (1) {
        START_COMMAND()
        deflection = GetConfiguration().GetAirplaneLength() * TIGLCreatorSettings::Instance().triangulationAccuracy();
    }

    TIGLCreatorVTKExportDialog settings(app);
    settings.setDeflection(deflection);

    if (settings.exec()) {
        START_COMMAND()
        writeToStatusBar("Calculating fused airplane, this can take a while");

        TiglReturnCode err =
            tiglExportMeshedGeometryVTK(m_cpacsHandle, fileName.toStdString().c_str(), settings.getDeflection());
        if (err != TIGL_SUCCESS) {
            displayTiglError("Error in function <u>tiglExportMeshedGeometryVTK</u>.", err);
        }

        writeToStatusBar("");
    }
}

void TIGLCreatorDocument::exportMeshedConfigVTKNoFuse()
{
    QString fileName;
    fileName = QFileDialog::getSaveFileName(app, tr("Save as..."), myLastFolder, tr("Export VTK(*.vtp)"));

    if (fileName.isEmpty()) {
        return;
    }

    double deflection = 1.0;
    if (1) {
        START_COMMAND()
        deflection = GetConfiguration().GetAirplaneLength() * TIGLCreatorSettings::Instance().triangulationAccuracy();
    }

    TIGLCreatorVTKExportDialog settings(app);
    settings.setDeflection(deflection);

    if (settings.exec()) {
        START_COMMAND()
        writeToStatusBar("Writing meshed vtk file");

        tigl::CTiglExportVtk exporter;
        bool okay =
            exporter.AddConfiguration(GetConfiguration(), tigl::TriangulatedExportOptions(settings.getDeflection()));

        okay = exporter.Write(fileName.toStdString()) && okay;
        writeToStatusBar("");

        if (!okay) {
            displayError(QString("Error while exporting to VTK."), "TIGL Error");
        }
    }
}

void TIGLCreatorDocument::exportWingBRep()
{
    QString wingUid = dlgGetWingOrRotorBladeSelection();
    if (wingUid == "") {
        return;
    }

    writeToStatusBar(tr("Saving Wing as BRep file..."));

    QString fileName = QFileDialog::getSaveFileName(app, tr("Save as..."), myLastFolder, tr("Export BRep(*.brep)"));

    if (!fileName.isEmpty()) {
        START_COMMAND()
        TiglReturnCode err =
            tiglExportWingBREPByUID(m_cpacsHandle, qstringToCstring(wingUid), qstringToCstring(fileName));
        if (err != TIGL_SUCCESS) {
            displayTiglError("Error in function <u>tiglExportWingBREPByUID</u>.", err);

            return;
        }
    }
}

void TIGLCreatorDocument::exportFuselageBRep()
{
    QString fuselageUid = dlgGetFuselageSelection("");
    if (fuselageUid == "") {
        return;
    }

    writeToStatusBar(tr("Saving Fuselage as BRep file..."));

    QString fileName = QFileDialog::getSaveFileName(app, tr("Save as..."), myLastFolder, tr("Export BRep(*.brep)"));

    if (!fileName.isEmpty()) {
        START_COMMAND()
        TiglReturnCode err =
            tiglExportFuselageBREPByUID(m_cpacsHandle, qstringToCstring(fuselageUid), qstringToCstring(fileName));
        if (err != TIGL_SUCCESS) {
            displayTiglError("Error in function <u>exportFuselageBRepByUID</u>.", err);

            return;
        }
    }
}

void TIGLCreatorDocument::exportFusedConfigBRep()
{
    QString fileName = QFileDialog::getSaveFileName(app, tr("Save as..."), myLastFolder, tr("Export BRep(*.brep)"));
    if (fileName.isEmpty()) {
        return;
    }

    START_COMMAND()

    TiglReturnCode err = tiglExportFusedBREP(m_cpacsHandle, qstringToCstring(fileName));
    if (err != TIGL_SUCCESS) {
        displayTiglError("Error in function <u>tiglExportBREP</u>.", err);
        return;
    }
}

void TIGLCreatorDocument::exportWingCurvesBRep()
{
    QString wingUid = dlgGetWingOrRotorBladeSelection();
    if (wingUid == "") {
        return;
    }

    writeToStatusBar(tr("Saving Wing Curves as BRep file..."));

    QString dirname = QFileDialog::getExistingDirectory(app, tr("Chose directory..."), myLastFolder,
                                                        QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);

    if (dirname == "") {
        return;
    }

    START_COMMAND()
    tigl::CCPACSWing& wing = GetConfiguration().GetWing(wingUid.toStdString());
    QString baseName       = QDir(std::string(dirname.toStdString() + "/" + wing.GetUID()).c_str()).absolutePath();

    TopoDS_Compound profiles;
    BRep_Builder builder;
    builder.MakeCompound(profiles);

    Handle(TopTools_HSequenceOfShape) allGuides = new TopTools_HSequenceOfShape;
    for (int isegment = 1; isegment <= wing.GetSegmentCount(); ++isegment) {
        // get profiles
        auto& segment = static_cast<tigl::CCPACSWingSegment&>(wing.GetSegment(isegment));
        builder.Add(profiles, segment.GetInnerWire());
        if (isegment == wing.GetSegmentCount()) {
            builder.Add(profiles, segment.GetOuterWire());
        }
    }

    // write profiles to brep
    std::string profFileName = baseName.toStdString() + "_profiles.brep";
    BRepTools::Write(profiles, profFileName.c_str());

    TopoDS_Compound guides = wing.GetGuideCurveWires();
    TopoDS_Iterator it(guides);
    if (it.More()) {
        // write to brep
        std::string guideFileName = baseName.toStdString() + "_guides.brep";
        BRepTools::Write(guides, guideFileName.c_str());
    }
}

void TIGLCreatorDocument::exportFuselageCurvesBRep()
{
    QString fuselageUid = dlgGetFuselageSelection("");
    if (fuselageUid == "") {
        return;
    }

    writeToStatusBar(tr("Saving Fuselage curves as BRep file..."));

    QString dirname = QFileDialog::getExistingDirectory(app, tr("Chose directory..."), myLastFolder,
                                                        QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);

    if (dirname == "") {
        return;
    }

    START_COMMAND()
    auto& fuselage   = GetConfiguration().GetFuselage(fuselageUid.toStdString());
    QString baseName = QDir(std::string(dirname.toStdString() + "/" + fuselage.GetUID()).c_str()).absolutePath();

    TopoDS_Compound profiles;
    BRep_Builder builder;
    builder.MakeCompound(profiles);

    Handle(TopTools_HSequenceOfShape) allGuides = new TopTools_HSequenceOfShape;
    for (int isegment = 1; isegment <= fuselage.GetSegmentCount(); ++isegment) {
        // get profiles
        auto& segment = static_cast<tigl::CCPACSFuselageSegment&>(fuselage.GetSegment(isegment));
        builder.Add(profiles, segment.GetStartWire());
        if (isegment == fuselage.GetSegmentCount()) {
            builder.Add(profiles, segment.GetEndWire());
        }
    }

    // write profiles to brep
    std::string profFileName = baseName.toStdString() + "_profiles.brep";
    BRepTools::Write(profiles, profFileName.c_str());

    TopoDS_Compound guides = fuselage.GetSegments().GetGuideCurveWires();
    TopoDS_Iterator it(guides);
    if (it.More()) {
        // write to brep
        std::string guideFileName = baseName.toStdString() + "_guides.brep";
        BRepTools::Write(guides, guideFileName.c_str());
    }
}

void TIGLCreatorDocument::drawFusedFuselage(const QString& Uid)
{
    removeAirfoil();
    QString fuselageUid = dlgGetFuselageSelection(Uid);
    if (fuselageUid == "") {
        return;
    }

    START_COMMAND()
    removeFuselage(fuselageUid);
    auto& fuselage = GetConfiguration().GetFuselage(fuselageUid.toStdString());
    app->getScene()->displayShape(fuselage.GetLoft(), true, getDefaultShapeColor());
}

void TIGLCreatorDocument::drawFusedWing(const QString& Uid)
{
    // check if function can be removed entirely
    drawWing(Uid);
}

void TIGLCreatorDocument::drawFusedAircraft()
{
    removeAirfoil();
    FuseDialog dialog(app);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    tigl::TiglFuseResultMode mode = tigl::HALF_PLANE;
    // make option
    if (!dialog.TrimWithFarField() && !dialog.UseSymmetries()) {
        mode = tigl::HALF_PLANE;
    }
    else if (!dialog.TrimWithFarField() && dialog.UseSymmetries()) {
        mode = tigl::FULL_PLANE;
    }
    else if (dialog.TrimWithFarField() && !dialog.UseSymmetries()) {
        mode = tigl::HALF_PLANE_TRIMMED_FF;
    }
    else if (dialog.TrimWithFarField() && dialog.UseSymmetries()) {
        mode = tigl::FULL_PLANE_TRIMMED_FF;
    }

    START_COMMAND()
    try {
        tigl::PTiglFusePlane fuser = GetConfiguration().AircraftFusingAlgo();
        fuser->SetResultMode(mode);
        PNamedShape airplane = fuser->FusedPlane();
        if (!airplane) {
            displayError("Error computing fused aircraft");
            return;
        }

        app->getScene()->deleteAllObjects();

        ListPNamedShape map = GroupFaces(airplane, tigl::NAMED_COMPOUNDS);
        ListPNamedShape::iterator it;
        int icol                      = 0;
        Quantity_NameOfColor colors[] = {Quantity_NOC_BLUE4,    Quantity_NOC_RED,   Quantity_NOC_GREEN,
                                         Quantity_NOC_MAGENTA1, Quantity_NOC_AZURE, Quantity_NOC_FIREBRICK};
        int ncolors                   = sizeof(colors) / sizeof(Quantity_NameOfColor);
        for (it = map.begin(); it != map.end(); ++it) {
            if (icol >= ncolors) {
                icol = 0;
            }
            PNamedShape shape = *it;
            if (shape) {
                app->getScene()->displayShape(shape, true, colors[icol++]);
            }
        }

        // get far field if available
        PNamedShape ff = fuser->FarField();
        if (ff) {
            Handle(AIS_Shape) shape = new AIS_Shape(ff->Shape());
            shape->SetMaterial(Graphic3d_NOM_PEWTER);
            shape->SetTransparency(0.6);
            app->getScene()->getContext()->Display(shape, Standard_True), getDefaultShapeColor();
        }
    }
    catch (tigl::CTiglError& error) {
        displayError(error.what());
    }
    catch (...) {
        displayError("Unknown Exception");
    }
}

void TIGLCreatorDocument::drawFusedAircraftTriangulation()
{
    FuseDialog dialog(app);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    tigl::TiglFuseResultMode mode = tigl::HALF_PLANE;
    // make option
    if (!dialog.TrimWithFarField() && !dialog.UseSymmetries()) {
        mode = tigl::HALF_PLANE;
    }
    else if (!dialog.TrimWithFarField() && dialog.UseSymmetries()) {
        mode = tigl::FULL_PLANE;
    }
    else if (dialog.TrimWithFarField() && !dialog.UseSymmetries()) {
        mode = tigl::HALF_PLANE_TRIMMED_FF;
    }
    else if (dialog.TrimWithFarField() && dialog.UseSymmetries()) {
        mode = tigl::FULL_PLANE_TRIMMED_FF;
    }

    START_COMMAND()
    try {
        tigl::PTiglFusePlane fuser = GetConfiguration().AircraftFusingAlgo();
        fuser->SetResultMode(mode);
        PNamedShape airplane = fuser->FusedPlane();
        if (!airplane) {
            displayError("Error computing fused aircraft");
            return;
        }

        app->getScene()->deleteAllObjects();
        TopoDS_Compound triangulation;
        createShapeTriangulation(airplane->Shape(), triangulation);

        app->getScene()->displayShape(triangulation, true, getDefaultShapeColor());
    }
    catch (tigl::CTiglError& error) {
        displayError(error.what());
    }
    catch (...) {
        displayError("Unknown Exception");
    }
}

void TIGLCreatorDocument::drawIntersectionLine()
{
    tigl::CCPACSConfiguration& config = GetConfiguration();
    tigl::CTiglUIDManager& uidManager = config.GetUIDManager();

    TIGLCreatorShapeIntersectionDialog dialog(uidManager, app);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    START_COMMAND()
    int mode                                        = dialog.GetMode();
    tigl::CTiglIntersectionCalculation* Intersector = nullptr;
    if (mode == 0) {
        // shape - shape
        std::string uid1 = dialog.GetShape1UID().toStdString();
        std::string uid2 = dialog.GetShape2UID().toStdString();
        writeToStatusBar(QString(tr("Calculating %1 ...")).arg(uid1.c_str()));
        const TopoDS_Shape& compoundOne = uidManager.GetGeometricComponent(uid1).GetLoft()->Shape();
        writeToStatusBar(QString(tr("Calculating %1 ...")).arg(uid2.c_str()));
        const TopoDS_Shape& compoundTwo = uidManager.GetGeometricComponent(uid2).GetLoft()->Shape();

        writeToStatusBar(tr("Calculating intersection... This may take a while!"));
        Intersector =
            new tigl::CTiglIntersectionCalculation(&config.GetShapeCache(), uid1, uid2, compoundOne, compoundTwo);
    }
    else if (mode == 1) {
        // shape - plane
        std::string uid = dialog.GetShapeUID().toStdString();
        writeToStatusBar(QString(tr("Calculating %1 ...")).arg(uid.c_str()));
        const TopoDS_Shape& compoundOne = uidManager.GetGeometricComponent(uid).GetLoft()->Shape();

        gp_Pnt p                = dialog.GetPoint().Get_gp_Pnt();
        tigl::CTiglPoint normal = dialog.GetNormal();
        if (normal.norm2() < 1e-7) {
            displayError("The plane normal vector must not be zero.");
            return;
        }
        gp_Dir n = normal.Get_gp_Pnt().XYZ();

        writeToStatusBar(tr("Calculating intersection... This may take a while!"));
        Intersector = new tigl::CTiglIntersectionCalculation(&config.GetShapeCache(), uid, compoundOne, p, n);
    }
    else if (mode == 2) {
        // shape - plane segment
        std::string uid = dialog.GetShapeSUID().toStdString();
        writeToStatusBar(QString(tr("Calculating %1 ...")).arg(uid.c_str()));
        const TopoDS_Shape& compound = uidManager.GetGeometricComponent(uid).GetLoft()->Shape();

        gp_Pnt p1               = dialog.GetPoint1().Get_gp_Pnt();
        gp_Pnt p2               = dialog.GetPoint2().Get_gp_Pnt();
        tigl::CTiglPoint normal = dialog.GetW();
        if (normal.norm2() < 1e-7) {
            displayError("The directional vector must not be zero.");
            return;
        }
        gp_Dir n = normal.Get_gp_Pnt().XYZ();
        writeToStatusBar(tr("Calculating intersection... This may take a while!"));
        Intersector = new tigl::CTiglIntersectionCalculation(&config.GetShapeCache(), uid, compound, p1, p2, n, false);
    }
    else {
        return;
    }

    if (Intersector->GetCountIntersectionLines() <= 0) {
        displayError(tr("Could not find any intersection between shapes"), "TIGL Error");
        writeToStatusBar("");
        return;
    }
    // load first wire
    for (int wireID = 1; wireID <= Intersector->GetCountIntersectionLines(); ++wireID) {
        app->getScene()->displayShape(Intersector->GetWire(wireID), true, getDefaultShapeColor());

        /* now calculate intersection and display single points */
        for (double eta = 0.0; eta <= 1.0; eta += 0.025) {
            gp_Pnt point = Intersector->GetPoint(eta, wireID);
            app->getScene()->displayPoint(point, "", Standard_False, 0, 0, 0, 1);
        }
    }
    app->getScene()->updateViewer();
    writeToStatusBar("");

    delete Intersector;
}

void TIGLCreatorDocument::drawWingComponentSegment(const QString& Uid)
{
    removeAirfoil();
    QString csUid = dlgGetWingComponentSegmentSelection(Uid);
    if (csUid == "") {
        return;
    }

    auto& cs = GetConfiguration().GetUIDManager().ResolveObject<tigl::CCPACSWingComponentSegment>(csUid.toStdString());

    auto objects = app->getScene()->GetShapeManager().GetIObjectsFromShapeName(Uid.toStdString());
    for (auto& obj : objects) {
        app->getScene()->getContext()->Remove(obj, Standard_False);
        app->getScene()->GetShapeManager().removeObject(obj);
    }

    removeWingFlaps(Uid);
    tigl::CCPACSWing& wing = GetConfiguration().GetWing(Uid.toStdString());

    // display component segment shape with transparency
    auto cs_shape = app->getScene()->displayShape(cs.GetLoft(), true, getDefaultShapeColor());
    app->getScene()->GetShapeManager().addObject(Uid.toStdString(), cs_shape);
    PNamedShape mirroredLoft = wing.GetMirroredLoft(cs.GetLoft()); 
        if (mirroredLoft)
        {
            auto shape = app->getScene()->displayShape(mirroredLoft, true, getDefaultShapeSymmetryColor());
            app->getScene()->GetShapeManager().addObject(Uid.toStdString(), shape);
            
        }

    app->getScene()->updateViewer();
}

void TIGLCreatorDocument::drawWingComponentSegmentPoints(const QString& Uid)
{
    removeAirfoil();
    QString csUid = dlgGetWingComponentSegmentSelection(Uid);
    if (csUid == "") {
        return;
    }

    START_COMMAND()
    double eta = 0.5, xsi = 0.5;

    while (EtaXsiDialog::getEtaXsi(app, eta, xsi) == QDialog::Accepted) {
        drawWingComponentSegmentPoint(csUid.toStdString(), eta, xsi);
    }
}

void TIGLCreatorDocument::drawWingShells(const QString& Uid)
{
    removeAirfoil();
    QString wingUid = dlgGetWingSelection(Uid);

    try {
        tigl::CCPACSWing& wing = GetConfiguration().GetWing(wingUid.toStdString());
        drawWingShells(wing);
    }
    catch (tigl::CTiglError& ex) {
        displayError(ex.what());
    }
    catch (const Standard_Failure& err) {
        displayError(err.GetMessageString());
    }
    catch (...) {
        displayError("Unknown error.");
    }
}

void TIGLCreatorDocument::drawWingStructure(const QString& Uid)
{
    
    removeAirfoil();
    QString csUid = dlgGetWingComponentSegmentSelection(Uid);
    if (csUid == "") {
        return;
    }

    // find component segment first
    tigl::CCPACSWingComponentSegment* cs = nullptr;
    QString WingUid = Uid;
    for (int i = 1; i <= GetConfiguration().GetWingCount(); ++i) {
        tigl::CCPACSWing& wing = GetConfiguration().GetWing(i);
        for (int j = 1; j <= wing.GetComponentSegmentCount(); ++j) {
            tigl::CCPACSWingComponentSegment& segment = wing.GetComponentSegment(j);
            if (segment.GetUID() == csUid.toStdString()) {
                cs = static_cast<tigl::CCPACSWingComponentSegment*>(&segment);
                WingUid = wing.GetDefaultedUID().c_str();
                break;
            }
        }
    }

    if (!cs || !cs->GetStructure()) {
        displayError("This wing has no structure defined.", "Information");
        return;
    }

    try {

        START_COMMAND()

        auto& cs =
            GetConfiguration().GetUIDManager().ResolveObject<tigl::CCPACSWingComponentSegment>(csUid.toStdString());

        if (!cs.GetStructure()) {
            displayError("This wing has no structure defined.", "Information");
            return;
        }
        
        auto objects = app->getScene()->GetShapeManager().GetIObjectsFromShapeName(WingUid.toStdString());
        for (auto& obj : objects) {
            app->getScene()->getContext()->Remove(obj, Standard_False);
            app->getScene()->GetShapeManager().removeObject(obj);
        }

        removeWingFlaps(WingUid);
        tigl::CCPACSWing& wing = GetConfiguration().GetWing(WingUid.toStdString());

        // display component segment shape with transparency
        auto cs_shape = app->getScene()->displayShape(cs.GetLoft(), true, Quantity_NOC_ShapeCol, 0.5);
        app->getScene()->GetShapeManager().addObject(WingUid.toStdString(), cs_shape);
        PNamedShape mirroredLoft = wing.GetMirroredLoft(cs.GetLoft()); 
            if (mirroredLoft)
            {
                auto shape = app->getScene()->displayShape(mirroredLoft, true, Quantity_NOC_ShapeCol, 0.5);
                app->getScene()->GetShapeManager().addObject(WingUid.toStdString(), shape);
                
            }

        const tigl::CCPACSWingCSStructure& structure = *cs.GetStructure();

        // draw spars
        for (int ispar = 1; ispar <= structure.GetSparSegmentCount(); ++ispar) {
            const tigl::CCPACSWingSparSegment& spar = structure.GetSparSegment(ispar);
            TopoDS_Shape sparGeom                   = spar.GetSparGeometry();
            auto spar_shape = app->getScene()->displayShape(sparGeom, true, Quantity_NOC_RED);
            app->getScene()->GetShapeManager().addObject(WingUid.toStdString(), spar_shape);

            PNamedShape loftNamed(new CNamedShape(sparGeom, WingUid.toStdString()));
            PNamedShape mirroredLoft = wing.GetMirroredLoft(loftNamed); 
            if (mirroredLoft)
            {
                auto shape = app->getScene()->displayShape(mirroredLoft, true, Quantity_NOC_RED);
                app->getScene()->GetShapeManager().addObject(WingUid.toStdString(), shape);
                
            }
        }

        // draw ribs
        for (int irib = 1; irib <= structure.GetRibsDefinitionCount(); ++irib) {
            const tigl::CCPACSWingRibsDefinition& rib = structure.GetRibsDefinition(irib);
            TopoDS_Shape ribGeom                      = rib.GetRibsGeometry();
            auto rib_shape = app->getScene()->displayShape(ribGeom, true, Quantity_NOC_RED);
            app->getScene()->GetShapeManager().addObject(WingUid.toStdString(), rib_shape);

            PNamedShape loftNamed(new CNamedShape(ribGeom, WingUid.toStdString()));
            tigl::CCPACSWing& wing = GetConfiguration().GetWing(WingUid.toStdString());
            PNamedShape mirroredLoft = wing.GetMirroredLoft(loftNamed); 
            if (mirroredLoft)
            {
                auto shape = app->getScene()->displayShape(mirroredLoft, true, Quantity_NOC_RED);
                app->getScene()->GetShapeManager().addObject(WingUid.toStdString(), shape);

            }
        }
    }
    catch (tigl::CTiglError& err) {
        displayError(QString("Error while computing the wing structure: \"%1\"").arg(err.what()));
    }
    catch (Standard_ConstructionError& err) {
        displayError(QString("Error while computing the wing structure: \"%1\"").arg(err.GetMessageString()));
    }
    catch (...) {
        displayError("Error while computing the wing structure.");
    }
}

void TIGLCreatorDocument::drawFarField()
{
    START_COMMAND()
    tigl::CCPACSFarField& farField = GetConfiguration().GetFarField();
    if (farField.GetType() != tigl::NONE) {
        Handle(AIS_Shape) shape = new AIS_Shape(farField.GetLoft()->Shape());
        shape->SetMaterial(Graphic3d_NOM_PEWTER);
        shape->SetTransparency(0.6);
        app->getScene()->getContext()->Display(shape, Standard_True);
        app->getViewer()->fitAll();
    }
}

void TIGLCreatorDocument::drawSystems()
{
    removeAirfoil();
    START_COMMAND()
    // Draw all generic systems
    for (int gs = 1; gs <= GetConfiguration().GetGenericSystemCount(); gs++) {
        tigl::CCPACSGenericSystem& genericSystem = GetConfiguration().GetGenericSystem(gs);

        try {
            app->getScene()->displayShape(genericSystem.GetLoft(), true, getDefaultShapeColor());

            if (genericSystem.GetSymmetryAxis() != TIGL_NO_SYMMETRY) {
                app->getScene()->displayShape(genericSystem.GetMirroredLoft()->Shape(), true,
                                              getDefaultShapeSymmetryColor());
            }
        }
        catch (const tigl::CTiglError& err) {
            const QString uid = QString::fromStdString(genericSystem.GetUID());
            displayError("Cannot display \"" + uid + "\": " + err.what());
        }
        catch (const Standard_Failure& err) {
            const QString uid = QString::fromStdString(genericSystem.GetUID());
            displayError("Cannot display \"" + uid + "\": " + err.GetMessageString());
        }
        catch (...) {
            const QString uid = QString::fromStdString(genericSystem.GetUID());
            displayError("Cannot display \"" + uid + "\": unknown error.");
        }
    }
}

void TIGLCreatorDocument::drawComponent()
{
    removeAirfoil();
    TIGLGeometryChoserDialog dialog(GetConfiguration().GetUIDManager(), app);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    START_COMMAND()
    foreach (QString componentUID, dialog.GetSelectedUids()) {
        drawComponentByUID(componentUID);
    }
}

void TIGLCreatorDocument::drawRotorProfiles()
{
    removeAirfoil();
    QString wingProfile = dlgGetRotorProfileSelection();
    try {
        tigl::CCPACSWingProfile& profile = GetConfiguration().GetWingProfile(wingProfile.toStdString());
        drawAirfoil(profile);
    }
    catch (tigl::CTiglError& ex) {
        displayError(ex.what());
    }
    catch (const Standard_Failure& err) {
        displayError(err.GetMessageString());
    }
    catch (...) {
        displayError("Unknown error.");
    }
}

void TIGLCreatorDocument::drawRotorBladeOverlayProfilePoints(const QString& Uid)
{
    removeAirfoil();
    QString wingUid = dlgGetRotorBladeSelection(Uid);
    try {
        tigl::CCPACSWing& wing = GetConfiguration().GetWing(wingUid.toStdString());
        drawWingOverlayProfilePoints(wing);
    }
    catch (tigl::CTiglError& ex) {
        displayError(ex.what());
    }
    catch (const Standard_Failure& err) {
        displayError(err.GetMessageString());
    }
    catch (...) {
        displayError("Unknown error.");
    }
}

void TIGLCreatorDocument::drawRotorBladeGuideCurves()
{
    removeAirfoil();
    // loop over all wings
    tigl::CCPACSConfiguration& config = GetConfiguration();
    int wingCount                     = static_cast<int>(config.GetWingCount());
    for (int i = 1; i <= wingCount; i++) {
        tigl::CCPACSWing& wing = config.GetWing(i);
        if (wing.IsRotorBlade()) {
            drawWingGuideCurves(wing);
        }
    }
}

void TIGLCreatorDocument::drawRotorBlade(const QString& Uid)
{
    removeAirfoil();
    QString wingUid = dlgGetRotorBladeSelection(Uid);
    try {
        tigl::CCPACSWing& wing = GetConfiguration().GetWing(wingUid.toStdString());
        drawWing(wing);
    }
    catch (tigl::CTiglError& ex) {
        displayError(ex.what());
    }
    catch (const Standard_Failure& err) {
        displayError(err.GetMessageString());
    }
    catch (...) {
        displayError("Unknown error.");
    }
}

void TIGLCreatorDocument::drawRotorBladeTriangulation(const QString& Uid)
{
    removeAirfoil();
    QString wingUid = dlgGetRotorBladeSelection(Uid);
    try {
        tigl::CCPACSWing& wing = GetConfiguration().GetWing(wingUid.toStdString());
        drawWingTriangulation(wing);
    }
    catch (tigl::CTiglError& ex) {
        displayError(ex.what());
    }
    catch (const Standard_Failure& err) {
        displayError(err.GetMessageString());
    }
    catch (...) {
        displayError("Unknown error.");
    }
}

void TIGLCreatorDocument::drawRotorBladeSamplePoints(const QString& Uid)
{
    removeAirfoil();
    QString wingUid = dlgGetRotorBladeSelection(Uid);
    try {
        tigl::CCPACSWing& wing = GetConfiguration().GetWing(wingUid.toStdString());
        drawWingSamplePoints(wing);
    }
    catch (tigl::CTiglError& ex) {
        displayError(ex.what());
    }
    catch (const Standard_Failure& err) {
        displayError(err.GetMessageString());
    }
    catch (...) {
        displayError("Unknown error.");
    }
}

void TIGLCreatorDocument::drawFusedRotorBlade(const QString& Uid)
{
    removeAirfoil();
    QString wingUid = dlgGetRotorBladeSelection(Uid);
    try {
        tigl::CCPACSWing& wing = GetConfiguration().GetWing(wingUid.toStdString());
        drawFusedWing(wing);
    }
    catch (tigl::CTiglError& ex) {
        displayError(ex.what());
    }
    catch (const Standard_Failure& err) {
        displayError(err.GetMessageString());
    }
    catch (...) {
        displayError("Unknown error.");
    }
}

void TIGLCreatorDocument::drawRotorBladeComponentSegment(const QString& Uid)
{
    removeAirfoil();
    QString csUid = dlgGetRotorBladeComponentSegmentSelection(Uid);
    if (csUid == "") {
        return;
    }

    for (int i = 1; i <= GetConfiguration().GetWingCount(); ++i) {
        tigl::CCPACSWing& wing = GetConfiguration().GetWing(i);
        for (int j = 1; j <= wing.GetComponentSegmentCount(); ++j) {
            auto& segment = static_cast<tigl::CCPACSWingComponentSegment&>(wing.GetComponentSegment(j));
            if (segment.GetUID() == csUid.toStdString()) {
                drawWingComponentSegment(segment);
                break;
            }
        }
    }
}

void TIGLCreatorDocument::drawRotorBladeComponentSegmentPoints(const QString& Uid)
{
    removeAirfoil();
    QString csUid = dlgGetRotorBladeComponentSegmentSelection(Uid);
    if (csUid == "") {
        return;
    }

    double eta = 0.5, xsi = 0.5;

    while (EtaXsiDialog::getEtaXsi(app, eta, xsi) == QDialog::Accepted) {
        drawWingComponentSegmentPoint(csUid.toStdString(), eta, xsi);
    }
}

void TIGLCreatorDocument::drawRotorBladeShells(const QString& Uid)
{
    removeAirfoil();
    QString wingUid = dlgGetRotorBladeSelection(Uid);
    try {
        tigl::CCPACSWing& wing = GetConfiguration().GetWing(wingUid.toStdString());
        drawWingShells(wing);
    }
    catch (tigl::CTiglError& ex) {
        displayError(ex.what());
    }
    catch (const Standard_Failure& err) {
        displayError(err.GetMessageString());
    }
    catch (...) {
        displayError("Unknown error.");
    }
}

void TIGLCreatorDocument::drawRotorByUID(const QString& uid)
{
    removeAirfoil();
    QString rotorUid = dlgGetRotorSelection(uid);
    if (rotorUid == "") {
        return;
    }

    START_COMMAND()
    tigl::CCPACSRotor& rotor = GetConfiguration().GetRotor(rotorUid.toStdString());
    if (!app->getScene()->GetShapeManager().HasShapeEntry(rotorUid.toStdString())) {
        // Draw segment loft
        app->getScene()->displayShape(rotor.GetLoft(), true, Quantity_NOC_RotorCol);

        // Draw rotor disk
        TopoDS_Shape rotorDisk = rotor.GetRotorDisk()->Shape();
        auto shape = app->getScene()->displayShape(rotorDisk, true, Quantity_NOC_RotorCol, 0.9);
        app->getScene()->GetShapeManager().addObject(rotorUid.toStdString(), shape);

        if (rotor.GetSymmetryAxis() == TIGL_NO_SYMMETRY) {
            return;
        }

        // Draw mirrored rotor
        shape = app->getScene()->displayShape(rotor.GetMirroredLoft()->Shape(), false, Quantity_NOC_MirrRotorCol);
        app->getScene()->GetShapeManager().addObject(rotorUid.toStdString(), shape);

        // Draw mirrored rotor disk
        gp_Ax2 mirrorPlane;
        if (rotor.GetSymmetryAxis() == TIGL_X_Z_PLANE) {
            mirrorPlane = gp_Ax2(gp_Pnt(0, 0, 0), gp_Dir(0., 1., 0.));
        }
        else if (rotor.GetSymmetryAxis() == TIGL_X_Y_PLANE) {
            mirrorPlane = gp_Ax2(gp_Pnt(0, 0, 0), gp_Dir(0., 0., 1.));
        }
        else if (rotor.GetSymmetryAxis() == TIGL_Y_Z_PLANE) {
            mirrorPlane = gp_Ax2(gp_Pnt(0, 0, 0), gp_Dir(1., 0., 0.));
        }
        gp_Trsf theTransformation;
        theTransformation.SetMirror(mirrorPlane);
        BRepBuilderAPI_Transform myBRepTransformation(rotorDisk, theTransformation);
        const TopoDS_Shape& mirrRotorDisk = myBRepTransformation.Shape();

        shape = app->getScene()->displayShape(mirrRotorDisk, true, Quantity_NOC_MirrRotorCol, 0.9);
        app->getScene()->GetShapeManager().addObject(rotorUid.toStdString(), shape);
    }
    else {
        IObjectList objects = app->getScene()->GetShapeManager().GetIObjectsFromShapeName(rotorUid.toStdString());
        for (auto& obj : objects) {
            app->getScene()->getContext()->Display(obj, Standard_False);
        }
        app->getScene()->getViewer()->Update();
    }
}

void TIGLCreatorDocument::drawRotor()
{
    removeAirfoil();
    QString rotorUid = dlgGetRotorSelection("");
    if (rotorUid == "") {
        return;
    }

    //clear screen
    app->getScene()->deleteAllObjects();

    drawRotorByUID(rotorUid);
}

void TIGLCreatorDocument::drawRotorDisk(const QString& uid)
{
    removeAirfoil();
    QString rotorUid = dlgGetRotorSelection(uid);
    if (rotorUid == "") {
        return;
    }

    tigl::CCPACSRotor& rotor = GetConfiguration().GetRotor(rotorUid.toStdString());

    START_COMMAND()

    //clear screen
    app->getScene()->deleteAllObjects();

    // Draw rotor disk
    TopoDS_Shape rotorDisk = rotor.GetRotorDisk()->Shape();
    app->getScene()->displayShape(rotorDisk, true, Quantity_NOC_RotorCol, 0.9);
}

void TIGLCreatorDocument::showRotorProperties(const QString& uid)
{
    removeAirfoil();
    QString rotorUid = dlgGetRotorSelection(uid);
    if (rotorUid == "") {
        return;
    }

    tigl::CCPACSRotor& rotor = GetConfiguration().GetRotor(rotorUid.toStdString());

    QString propertiesText;
    QString valueText;
    tigl::CTiglPoint tmpPoint;

    {
        START_COMMAND()

#define ADD_PROPERTY_TEXT(propertyName, text)                                                                          \
    try {                                                                                                              \
        valueText = (text);                                                                                            \
    }                                                                                                                  \
    catch (...) {                                                                                                      \
        valueText = "ERROR";                                                                                           \
    }                                                                                                                  \
    propertiesText += QString("<b>%1:</b> %2<br/>").arg(propertyName).arg(valueText);

        ADD_PROPERTY_TEXT("UID", QString::fromStdString(rotor.GetUID()));
        ADD_PROPERTY_TEXT("Type", QString::number(rotor.GetDefaultedType()));
        ADD_PROPERTY_TEXT("Name", QString::fromStdString(rotor.GetName()));
        ADD_PROPERTY_TEXT("Description", QString::fromStdString(rotor.GetDescription().get_value_or("")));

        tmpPoint = rotor.GetTranslation();
        ADD_PROPERTY_TEXT("Translation", "(" + QString::number(tmpPoint.x) + "; " + QString::number(tmpPoint.y) + "; " +
                                             QString::number(tmpPoint.z) + ")")
        ADD_PROPERTY_TEXT("RPM", QString::number(rotor.GetNominalRotationsPerMinute()));
        ADD_PROPERTY_TEXT("Tip Speed", QString::number(rotor.GetTipSpeed()));
        ADD_PROPERTY_TEXT("RotorBladeAttachmentCount", QString::number(rotor.GetRotorBladeAttachmentCount()));
        ADD_PROPERTY_TEXT("RotorBladeCount", QString::number(rotor.GetRotorBladeCount()));
        ADD_PROPERTY_TEXT("Radius", QString::number(rotor.GetRadius()));
        ADD_PROPERTY_TEXT("Total blade planform area", QString::number(rotor.GetTotalBladePlanformArea()));
        ADD_PROPERTY_TEXT("Reference area", QString::number(rotor.GetReferenceArea()));
        ADD_PROPERTY_TEXT("Solidity", QString::number(rotor.GetSolidity()));
        ADD_PROPERTY_TEXT("Surface area", QString::number(rotor.GetSurfaceArea()));
        ADD_PROPERTY_TEXT("Volume", QString::number(rotor.GetVolume()));

        if (rotor.GetRotorBladeCount() > 0) {
            propertiesText += "<br/>";
            tigl::CTiglAttachedRotorBlade& blade = rotor.GetRotorBlade(1);

            ADD_PROPERTY_TEXT("Blade 1 Root Radius", QString::number(blade.GetLocalRadius(1, 0.)));
            ADD_PROPERTY_TEXT("Blade 1 Tip Radius", QString::number(blade.GetLocalRadius(
                                                        blade.GetUnattachedRotorBlade().GetSegmentCount(), 1.)));
            ADD_PROPERTY_TEXT("Blade 1 Root Chord", QString::number(blade.GetLocalChord(1, 0.)));
            ADD_PROPERTY_TEXT("Blade 1 Tip Chord", QString::number(blade.GetLocalChord(
                                                       blade.GetUnattachedRotorBlade().GetSegmentCount(), 1.)));

            ADD_PROPERTY_TEXT("Blade 1 Root Twist", QString::number(blade.GetLocalTwistAngle(1, 0.)));
            ADD_PROPERTY_TEXT("Blade 1 Tip Twist", QString::number(blade.GetLocalTwistAngle(
                                                       blade.GetUnattachedRotorBlade().GetSegmentCount(), 1.)));
        }
    }

    QMessageBox msgBox;
    msgBox.setText("Properties of rotor '" + rotorUid + "':");
    msgBox.setInformativeText(propertiesText);

    msgBox.exec();
}

Quantity_Color TIGLCreatorDocument::getDefaultShapeColor()
{
    QColor defaultShapeColor = app->getSettings().shapeColor();
    return Quantity_Color(defaultShapeColor.red() / 255., defaultShapeColor.green() / 255.,
                          defaultShapeColor.blue() / 255., Quantity_TOC_RGB);
}

Quantity_Color TIGLCreatorDocument::getDefaultShapeSymmetryColor()
{
    QColor defaultShapeColor = app->getSettings().shapeSymmetryColor();
    return Quantity_Color(defaultShapeColor.red() / 255., defaultShapeColor.green() / 255.,
                          defaultShapeColor.blue() / 255., Quantity_TOC_RGB);
}

/*
 * Draw the input airfoil and sample some points on it
 */
void TIGLCreatorDocument::drawAirfoil(tigl::CCPACSWingProfile& profile)
{
    displayedShapeNames = app->getScene()->GetShapeManager().GetDisplayedShapeNames();
    app->getScene()->deleteAllObjects();

    TopoDS_Wire wire = profile.GetWire();
    auto WireObj = app->getScene()->displayShape(wire, true, getDefaultShapeColor());
    app->getScene()->GetShapeManager().addObject(std::string("airfoil"), WireObj);

    // Leading/trailing edges
    gp_Pnt lePoint = profile.GetLEPoint();
    gp_Pnt tePoint = profile.GetTEPoint();

    std::ostringstream text;
    text << "LE(" << lePoint.X() << ", " << lePoint.Y() << ", " << lePoint.Z() << ")";
    app->getScene()->displayPoint(lePoint, const_cast<char*>(text.str().c_str()), Standard_False, 0.0, 0.0, 0.0, 2.0);
    text.str("");
    text << "TE(" << tePoint.X() << ", " << tePoint.Y() << ", " << tePoint.Z() << ")";
    app->getScene()->displayPoint(tePoint, const_cast<char*>(text.str().c_str()), Standard_False, 0.0, 0.0, 0.0, 2.0);
    text.str("");

    gp_Lin gpline = gce_MakeLin(lePoint, tePoint);

    // Lets make a limited line for display reasons
    Standard_Real length = lePoint.Distance(tePoint);
    if (length > 0.0) {
        Handle(Geom_TrimmedCurve) trimmedLine = GC_MakeSegment(gpline, -length * 0.2, length * 1.2);
        TopoDS_Edge le_te_edge                = BRepBuilderAPI_MakeEdge(trimmedLine);
        app->getScene()->displayShape(le_te_edge, true, getDefaultShapeSymmetryColor());
    }

    // display points in case of a few sample points
    const std::vector<tigl::CTiglPoint>& fewPointList = profile.GetProfileAlgo()->GetSamplePoints();
    if (fewPointList.size() < 15 && !fewPointList.empty()) {
        for (unsigned int i = 0; i < fewPointList.size(); ++i) {
            const tigl::CTiglPoint& p = fewPointList.at(i);
            std::stringstream str;
            str << i << ": (" << p.x << ", " << p.y << ", " << p.z << ")";
            gp_Pnt pnt = p.Get_gp_Pnt();
            app->getScene()->displayPoint(pnt, str.str().c_str(), Standard_False, 0., 0., 0., 6.);
        }
    }
    else {
        // Draw some points on the wing profile
        for (double xsi = 0.1; xsi <= 0.9; xsi = xsi + 0.2) {
            try {
                gp_Pnt chordPoint = profile.GetChordPoint(xsi);
                text << "CPT(" << xsi << ")";
                text << "(" << chordPoint.X() << ", " << chordPoint.Y() << ", " << chordPoint.Z() << ")";
                app->getScene()->displayPoint(chordPoint, const_cast<char*>(text.str().c_str()), Standard_False, 0.0,
                                              0.0, 0.0, 2.0);
                text.str("");
            }
            catch (tigl::CTiglError& ex) {
                displayError(ex.what());
            }
            catch (const Standard_Failure& err) {
                displayError(err.GetMessageString());
            }
            catch (...) {
                displayError("Unknown error.");
            }

            try {
                gp_Pnt upperPoint = profile.GetUpperPoint(xsi);
                text << "UPT(" << xsi << ")";
                text << "(" << upperPoint.X() << ", " << upperPoint.Y() << ", " << upperPoint.Z() << ")";
                app->getScene()->displayPoint(upperPoint, const_cast<char*>(text.str().c_str()), Standard_False, 0.0,
                                              0.0, 0.0, 2.0);
                text.str("");
            }
            catch (tigl::CTiglError& ex) {
                displayError(ex.what());
            }
            catch (const Standard_Failure& err) {
                displayError(err.GetMessageString());
            }
            catch (...) {
                displayError("Unknown error.");
            }

            try {
                gp_Pnt lowerPoint = profile.GetLowerPoint(xsi);
                text << "LPT(" << xsi << ")";
                text << "(" << lowerPoint.X() << ", " << lowerPoint.Y() << ", " << lowerPoint.Z() << ")";
                app->getScene()->displayPoint(lowerPoint, const_cast<char*>(text.str().c_str()), Standard_False, 0.0,
                                              0.0, 0.0, 2.0);
                text.str("");
            }
            catch (tigl::CTiglError& ex) {
                displayError(ex.what());
            }
            catch (const Standard_Failure& err) {
                displayError(err.GetMessageString());
            }
            catch (...) {
                displayError("Unknown error.");
            }
        }
    }

    app->getViewer()->viewLeft();
    app->getViewer()->fitAll();
}

void TIGLCreatorDocument::removeAirfoil()
{

    auto objects = app->getScene()->GetShapeManager().GetIObjectsFromShapeName("airfoil");
    for (auto& obj : objects) {
        app->getScene()->getContext()->Remove(obj, Standard_False);
        app->getScene()->GetShapeManager().removeObject(obj);
    }
    
    if (!objects.empty())
    {
        app->getScene()->deleteAllObjects();
        for (const auto& name : displayedShapeNames) {
                    drawComponentByUID(QString::fromStdString(name));
        }
        app->getViewer()->viewAxo();
        app->getViewer()->fitAll();
    }
}

/*
 * Draw the input wing together with profile points
 */
void TIGLCreatorDocument::drawWingOverlayProfilePoints(tigl::CCPACSWing& wing)
{
    START_COMMAND()
    
    drawWing(QString::fromStdString(wing.GetUID()));

    for (int i = 1; i <= wing.GetSegmentCount(); i++) {
        // Get segment
        auto& segment = (tigl::CCPACSWingSegment&)wing.GetSegment(i);
        // Get inner profile point list
        tigl::CTiglWingConnection& innerConnection                 = segment.GetInnerConnection();
        tigl::CCPACSWingProfile& innerProfile                      = innerConnection.GetProfile();
        const std::vector<tigl::CTiglPoint>& innerProfilePointList = innerProfile.GetProfileAlgo()->GetSamplePoints();
        // get points and transform them
        tigl::CTiglTransformation innerT = innerConnection.GetSectionElementTransformation();
        innerT.PreMultiply(innerConnection.GetSectionTransformation());
        innerT.PreMultiply(innerConnection.GetPositioningTransformation());
        innerT.PreMultiply(wing.GetTransformationMatrix());
        for (const auto& j : innerProfilePointList) {

            gp_Pnt pnt = j.Get_gp_Pnt();
            pnt        = innerT.Transform(pnt);

            auto point = app->getScene()->displayPoint(pnt, "", Standard_False, 0.0, 0.0, 0.0, 2.0);
            app->getScene()->GetShapeManager().addObject(wing.GetUID(), point);
        }

        // Get outer profile point list
        tigl::CTiglWingConnection& outerConnection                 = segment.GetOuterConnection();
        tigl::CCPACSWingProfile& outerProfile                      = outerConnection.GetProfile();
        const std::vector<tigl::CTiglPoint>& outerProfilePointList = outerProfile.GetProfileAlgo()->GetSamplePoints();

        // get points and transform them
        tigl::CTiglTransformation outerT = outerConnection.GetSectionElementTransformation();
        outerT.PreMultiply(outerConnection.GetSectionTransformation());
        outerT.PreMultiply(outerConnection.GetPositioningTransformation());
        outerT.PreMultiply(wing.GetTransformationMatrix());
        for (const auto& j : outerProfilePointList) {

            gp_Pnt pnt = j.Get_gp_Pnt();
            pnt        = outerT.Transform(pnt);

            auto point = app->getScene()->displayPoint(pnt, "", Standard_False, 0.0, 0.0, 0.0, 2.0);
            app->getScene()->GetShapeManager().addObject(wing.GetUID(), point);
        }
    }
    app->getScene()->updateViewer();
}

/*
 * Draw the input wing
 */
void TIGLCreatorDocument::drawWing(tigl::CCPACSWing& wing)
{
    START_COMMAND()

    app->getScene()->deleteAllObjects();

    for (int i = 1; i <= wing.GetSegmentCount(); i++) {
        // Draw segment loft
        app->getScene()->displayShape(wing.GetSegment(i).GetLoft(), true, getDefaultShapeColor());
    }
}

/*
 * Draw the triangulation of the input wing
 */
void TIGLCreatorDocument::drawWingTriangulation(tigl::CCPACSWing& wing)
{
    START_COMMAND()

    //clear screen
    removeWing(QString::fromStdString(wing.GetUID()));
    removeWingFlaps(QString::fromStdString(wing.GetUID()));

    //we do not fuse segments anymore but build it from scratch with the profiles
    const TopoDS_Shape& fusedWing = wing.GetLoft()->Shape();

    TopoDS_Compound compound;
    createShapeTriangulation(fusedWing, compound);
    auto shape = app->getScene()->displayShape(compound, true, getDefaultShapeColor());
    app->getScene()->GetShapeManager().addObject(wing.GetUID(), shape);

    PNamedShape loftNamed(new CNamedShape(compound, wing.GetUID().c_str()));
    PNamedShape mirroredLoft = wing.GetMirroredLoft(loftNamed); 
        if (mirroredLoft)
        {
            auto shape = app->getScene()->displayShape(mirroredLoft, true, getDefaultShapeSymmetryColor());
            app->getScene()->GetShapeManager().addObject(wing.GetUID(), shape);
        }
    app->getScene()->updateViewer();
}

/*
 * Draw the input wing together with sampled points
 */
void TIGLCreatorDocument::drawWingSamplePoints(tigl::CCPACSWing& wing)
{
    START_COMMAND()

    int wingIndex = 0;
    for (int i = 1; i <= GetConfiguration().GetWingCount(); ++i) {
        tigl::CCPACSWing& curWing = GetConfiguration().GetWing(i);
        if (wing.GetUID() == curWing.GetUID()) {
            wingIndex = i;
            break;
        }
    }

    if (wingIndex <= 0) {
        return;
    }

    removeWing(QString::fromStdString(wing.GetUID()));
    removeWingFlaps(QString::fromStdString(wing.GetUID()));

    for (int segmentIndex = 1; segmentIndex <= wing.GetSegmentCount(); segmentIndex++) {
        // Draw segment loft
        auto& segment = (tigl::CCPACSWingSegment&)wing.GetSegment(segmentIndex);

        auto shape = app->getScene()->displayShape(segment.GetLoft(), true, getDefaultShapeColor());
        app->getScene()->GetShapeManager().addObject(wing.GetUID(), shape);

        PNamedShape mirroredLoft = wing.GetMirroredLoft(segment.GetLoft()); 
            if (mirroredLoft)
            {
                auto shape = app->getScene()->displayShape(mirroredLoft, true, getDefaultShapeSymmetryColor());
                app->getScene()->GetShapeManager().addObject(wing.GetUID(), shape);
                
            }
        
        // Draw some points on the wing segment
        for (double eta = 0.0; eta <= 1.0; eta += 0.1) {
            for (double xsi = 0.0; xsi <= 1.0; xsi += 0.1) {
                double x, y, z;
                tiglWingGetUpperPoint(m_cpacsHandle, wingIndex, segmentIndex, eta, xsi, &x, &y, &z);

                auto point = app->getScene()->displayPoint(gp_Pnt(x, y, z), "", Standard_False, 0., 0., 0., 1.);
                app->getScene()->GetShapeManager().addObject(wing.GetUID(), point);

                tiglWingGetLowerPoint(m_cpacsHandle, wingIndex, segmentIndex, eta, xsi, &x, &y, &z);

                point = app->getScene()->displayPoint(gp_Pnt(x, y, z), "", Standard_False, 0., 0., 0., 1.);
                app->getScene()->GetShapeManager().addObject(wing.GetUID(), point);
            }
        }
    }
    app->getScene()->updateViewer();
}

/*
 * Draw the input wing loft
 */
void TIGLCreatorDocument::drawFusedWing(tigl::CCPACSWing& wing)
{
    START_COMMAND()
    app->getScene()->deleteAllObjects();
    app->getScene()->displayShape(wing.GetLoft(), true, getDefaultShapeColor());
}

/*
 * Draw the input wing component segment
 */
void TIGLCreatorDocument::drawWingComponentSegment(tigl::CCPACSWingComponentSegment& segment)
{
    START_COMMAND()
    app->getScene()->deleteAllObjects();

    app->getScene()->displayShape(segment.GetLoft(), true, getDefaultShapeColor());
}

/*
 * Draw a point on the input wing component segment
 */
void TIGLCreatorDocument::drawWingComponentSegmentPoint(const std::string& csUID, const double& eta, const double& xsi)
{
    // here are two alternative methods to determine the 3d point of the CS
#if 0
        // A more indirect method, good to debug errors in CCPACSWingComponentSegment::findSegment
        char * wingUID, * segmentUID;
        double alpha, beta;
        TiglReturnCode ret = tiglWingComponentSegmentPointGetSegmentEtaXsi(
                    getCpacsHandle(),
                             csUID.c_str(),
                    eta, xsi,
                    &wingUID,
                    &segmentUID,
                    &alpha, &beta);

        if (ret == TIGL_SUCCESS){
            tigl::CCPACSWing& wing = GetConfiguration().GetWing(wingUID);
            tigl::CCPACSWingSegment& segment = dynamic_cast<tigl::CCPACSWingSegment&>(wing.GetSegment(segmentUID));
            gp_Pnt point = segment.GetChordPoint(alpha, beta);
            app->getContext().DisplayPoint(point, "", Standard_True, 0,0,0,1.0);
        }
        else {
            displayError(QString("Error in <b>tiglWingComponentSegmentPointGetSegmentEtaXsi</b>. ReturnCode: %1").arg(ret), "Error");
        }
#else
    double x, y, z;
    TiglReturnCode ret = tiglWingComponentSegmentGetPoint(getCpacsHandle(), csUID.c_str(), eta, xsi, &x, &y, &z);
    if (ret == TIGL_SUCCESS) {
        gp_Pnt point(x, y, z);
        app->getScene()->displayPoint(point, "", Standard_True, 0, 0, 0, 1.0);
    }
    else {
        displayError(QString("Error in <b>tiglWingComponentSegmentPointGetPoint</b>. ReturnCode: %1").arg(ret),
                     "Error");
    }
#endif
}

/*
 * Draw upper and lower surface of the input wing
 */
void TIGLCreatorDocument::drawWingShells(tigl::CCPACSWing& wing)
{
    START_COMMAND()

    removeWing(QString::fromStdString(wing.GetUID()));
    removeWingFlaps(QString::fromStdString(wing.GetUID()));
    
    TopoDS_Shape shapes[2] = {wing.GetUpperShape(), wing.GetLowerShape()};
    Quantity_NameOfColor colors[2] = {Quantity_NOC_GREEN, Quantity_NOC_RED};
    for (int i = 0; i < 2; ++i) {

        auto shape = app->getScene()->displayShape(shapes[i], true, colors[i]);
        app->getScene()->GetShapeManager().addObject(wing.GetUID(), shape);

        PNamedShape loftNamed(new CNamedShape(shapes[i], wing.GetUID().c_str()));
        PNamedShape mirroredLoft = wing.GetMirroredLoft(loftNamed);
        if (mirroredLoft) {
            auto shape = app->getScene()->displayShape(mirroredLoft, true, colors[i]);
            app->getScene()->GetShapeManager().addObject(wing.GetUID(), shape);
        }
    }
    app->getScene()->getViewer()->Update();
}

/*
 * Reads triangles from Mesh of shape and creates vertices and triangular faces
 */
void TIGLCreatorDocument::createShapeTriangulation(const TopoDS_Shape& shape, TopoDS_Compound& compound)
{
    meshShape(shape, TIGLCreatorSettings::Instance().triangulationAccuracy());
    BRep_Builder builder;
    builder.MakeCompound(compound);
    builder.Add(compound, shape);

    TopExp_Explorer faceExplorer;

    for (faceExplorer.Init(shape, TopAbs_FACE); faceExplorer.More(); faceExplorer.Next()) {
        TopoDS_Face face = TopoDS::Face(faceExplorer.Current());
        TopLoc_Location location;
        Handle(Poly_Triangulation) triangulation = BRep_Tool::Triangulation(face, location);
        if (triangulation.IsNull()) {
            continue;
        }

        gp_Trsf nodeTransformation = location;

        int index1, index2, index3;
        for (int j = 1; j <= triangulation->NbTriangles(); j++) {
            const Poly_Triangle& triangle = triangulation->Triangle(j);
            triangle.Get(index1, index2, index3);
            gp_Pnt point1 = triangulation->Node(index1).Transformed(nodeTransformation);
            gp_Pnt point2 = triangulation->Node(index2).Transformed(nodeTransformation);
            gp_Pnt point3 = triangulation->Node(index3).Transformed(nodeTransformation);

            BRepBuilderAPI_MakeEdge edge1(point1, point2);
            BRepBuilderAPI_MakeEdge edge2(point2, point3);
            BRepBuilderAPI_MakeEdge edge3(point3, point1);
            if (edge1.IsDone()) {
                builder.Add(compound, edge1);
            }
            if (edge2.IsDone()) {
                builder.Add(compound, edge2);
            }
            if (edge3.IsDone()) {
                builder.Add(compound, edge3);
            }
        }
    }
}

TiglCPACSConfigurationHandle TIGLCreatorDocument::getCpacsHandle() const
{
    return this->m_cpacsHandle;
}

void TIGLCreatorDocument::updateCpacsConfigurationFromString(const std::string& tixiContent)
{
    if (m_cpacsHandle < 1) {
        LOG(ERROR) << " TIGLCreatorDocument::updateCpacsConfigurationFromString: No model seems to be open.";
        return;
    }

    START_COMMAND();

    std::string modelUID = GetConfiguration().GetUID();

    //save filepath from old configuration
    auto cCPACSPath = GetLoadedConfigurationFileName().toStdString();

    tiglCloseCPACSConfiguration(m_cpacsHandle);
    m_cpacsHandle = -1;
    app->getScene()->deleteAllObjects();

    QStringList configurations;
    app->getScene()->getContext()->SetDisplayMode(AIS_Shaded, Standard_False);
    TixiDocumentHandle tixiHandle = -1;

    ReturnCode tixiRet = tixiImportFromString(tixiContent.c_str(), &tixiHandle);

    //set future filepath for new configuration to former config-path
    tixiSetDocumentPath(tixiHandle, cCPACSPath.c_str());

    if (tixiRet != SUCCESS) {
        displayError(QString("TIGLCreatorDocument::updateCpacsConfigurationFromString: Error in function "
                             "<u>tixiOpenDocument</u> when importing the string Error code: %1")
                         .arg(tixiRet),
                     "TIXI Error");
        return;
    }

    TiglReturnCode tiglRet = TIGL_UNINITIALIZED;
    tiglRet                = tiglOpenCPACSConfiguration(tixiHandle, modelUID.c_str(), &m_cpacsHandle);

    if (tiglRet != TIGL_SUCCESS) {
        tixiCloseDocument(tixiHandle);
        m_cpacsHandle = -1;
        displayError(QString("TIGLCreatorDocument::updateCpacsConfigurationFromString: "
                             "<u>tiglOpenCPACSConfiguration</u> returned %1")
                         .arg(tiglGetErrorString(tiglRet)),
                     "Error while reading in CPACS configuration");
        return;
    }

    drawConfiguration();
    emit documentUpdated(m_cpacsHandle);
}
