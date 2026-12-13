/*
* Copyright (C) 2007-2013 German Aerospace Center (DLR/SC)
*
* Created: 2010-08-13 Markus Litz <Markus.Litz@dlr.de>
* Changed: $Id: TIGLCreatorWindow.cpp 214 2012-10-16 09:20:45Z martinsiggel $
*
* Version: $Revision: 214 $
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
#define _USE_MATH_DEFINES

#include <QtGui>
#include <QFileDialog>
#include <QTextStream>
#include <QFileInfo>
#include <QString>
#include <QShortcut>
#include <QTimer>
#include <QProcessEnvironment>
#include <QMessageBox>
#include <Standard_Failure.hxx>


#include "TIGLCreatorWindow.h"
#include "CPACSTreeWidget.h"
#include "ModificatorContainerWidget.h"
#include "TIGLCreatorSettingsDialog.h"
#include "TIGLCreatorDrawVectorDialog.h"
#include "TIGLCreatorDocument.h"
#include "TIGLCreatorInputoutput.h"
#include "TIGLDebugStream.h"
#include "TIGLScriptEngine.h"
#include "CommandLineParameters.h"
#include "TIGLCreatorSettings.h"
#include "TIGLCreatorConsole.h"
#include "TIGLCreatorControlFile.h"
#include "TIGLCreatorErrorDialog.h"
#include "TIGLCreatorLogHistory.h"
#include "TIGLCreatorLogRedirection.h"
#include "TIGLCreatorLightSourceManager.h"
#include "TIGLCreatorOthersWidget.h"
#include "CTiglLogSplitter.h"
#include "TIGLCreatorLoggerHTMLDecorator.h"
#include "TIGLCreatorScreenshotDialog.h"
#include "TIGLCreatorScopedCommand.h"
#include "DrawOptionsActions.h"
#include "tigl_config.h"
#include "api/tigl_version.h"
#include "TIGLCreatorMaterials.h"
#include "CCPACSConfigurationManager.h"
#include "TIGLCreatorNewFileDialog.h"
#include "TIGLCreatorAddSpotlightDialog.h"
#include "StandardizeDialog.h"
#include <tixicpp.h>

#include <cstdlib>
#include <filesystem>

namespace
{
    QString makeLink(const QString& linkText, const QString& address) {
        return QString("<a style='color: #8eceff;' href='%1'>%2</a>").arg(address).arg(linkText);
    }
}

TIGLCreatorWindow::TIGLCreatorWindow()
    : myLastFolder(tr(""))
    , cpacsConfiguration(nullptr)
{
    setupUi(this);

    setTiglWindowTitle(QString("TiGLCreator"));

    undoStack = new QUndoStack(this);

    // setup dock widgets

    viewDisplayMenu->addSeparator();
    QAction* showConsoleAction = consoleDockWidget->toggleViewAction();
    showConsoleAction->setShortcut(QKeySequence(tr("Alt+C")));
    viewDisplayMenu->addAction(showConsoleAction);

    QAction* showTreeAction = treeDockWidget->toggleViewAction();
    showTreeAction->setShortcut(QKeySequence(tr("Alt+M")));
    viewDisplayMenu->addAction(showTreeAction);

    QAction* showModificatorAction = editorDockWidget->toggleViewAction();
    showModificatorAction->setShortcut(QKeySequence(tr("Alt+Shift+M")));
    viewDisplayMenu->addAction(showModificatorAction);

    // add undo-redo functionality to toolbar and menu

    QAction* undoAction = undoStack->createUndoAction(this, tr("&Undo"));
    QIcon undoIcon(":/gfx/undo-edit.png");
    undoIcon.addFile(":/gfx/undo-edit-disabled.png", QSize(), QIcon::Mode::Disabled);
    undoAction->setIcon(undoIcon);
    undoAction->setShortcuts(QKeySequence::Undo);

    QAction* redoAction = undoStack->createRedoAction(this, tr("&Redo"));
    QIcon redoIcon(":/gfx/redo-edit.png");
    redoIcon.addFile(":/gfx/redo-edit-disabled.png", QSize(), QIcon::Mode::Disabled);
    redoAction->setIcon(redoIcon);
    redoAction->setShortcuts(QKeySequence::Redo);

    //add actions to menu
    menuEdit->addAction(undoAction);
    menuEdit->addAction(redoAction);

    //add actions in equivalent order to menu
    toolBar->insertAction(settingsAction, redoAction);
    toolBar->insertAction(redoAction,undoAction);

    //add seperators between submenu items
    toolBar->insertSeparator(settingsAction);
    toolBar->insertSeparator(undoAction);

    // settings

    tiglCreatorSettings = &TIGLCreatorSettings::Instance();
    settingsDialog = new TIGLCreatorSettingsDialog(*tiglCreatorSettings, this);

    myScene  = new TIGLCreatorContext(undoStack);
    myScene->applyGridSettings();

    myOCC->setContext(myScene);

    // refresh display options UI when the scene reports display-attribute changes
    connect(myScene, &TIGLCreatorContext::displayAttributesChanged,
        this, &TIGLCreatorWindow::onSceneDisplayAttributesChanged);

    // create light source manager and wire it to the corresponding "others" widget
    lightSourceManager = new TIGLCreatorLightSourceManager(myOCC, this);
    othersWidget->setLightSourceManager(lightSourceManager);
    myOCC->setLightSourceManager(lightSourceManager);

    // we create a timer to workaround QFileSystemWatcher bug,
    // which emits multiple signals in a few milliseconds. This caused
    // TIGLCreator to also open a document many times.
    // Now, when we get a signal, we start the timer and only after the
    // timer times out, we reopen the cpacs config
    openTimer = new QTimer(this);
    openTimer->setSingleShot(true);
    // the timeout of 200ms is a bit arbitrary but should be conservative enough
    // to catch all events
    openTimer->setInterval(200);

    watcher = nullptr;

    //redirect everything to TIGL console, let error messages be printed in red
    stdoutStream = new QDebugStream(std::cout);
    errorStream  = new QDebugStream(std::cerr);
    errorStream->setMarkup("<b><font color=\"red\">","</font></b>");


    // insert two loggers, one for the log history and one for the console
    CSharedPtr<tigl::CTiglLogSplitter> splitter(new tigl::CTiglLogSplitter);
    logHistory = CSharedPtr<TIGLCreatorLogHistory>(new TIGLCreatorLogHistory);
    logHistory->SetVerbosity(TILOG_DEBUG4);
    splitter->AddLogger(logHistory);

    logDirect = CSharedPtr<TIGLCreatorLogRedirection>(new TIGLCreatorLogRedirection);
    logDirect->SetVerbosity(TILOG_WARNING);
    tigl::PTiglLogger logHTMLDecorator(new TIGLCreatorLoggerHTMLDecorator(logDirect));
    splitter->AddLogger(logHTMLDecorator);

    // register logger at tigl
    tigl::CTiglLogging::Instance().SetLogger(splitter);

    QPalette p = console->palette();
    p.setColor(QPalette::Base, Qt::black);
    console->setPalette(p);

    //cpacsConfiguration = new TIGLCreatorDocument(this);
    scriptEngine = new TIGLScriptEngine(this);

    setAcceptDrops(true);

    // creator init
    modificatorModel = new ModificatorModel(modificatorContainerWidget, myScene, undoStack, this);
    treeWidget->SetModel(modificatorModel);

    connect(treeWidget, SIGNAL(newSelectedTreeItem(cpcr::CPACSTreeItem*)), this, SLOT(onTreeSelectionChanged(cpcr::CPACSTreeItem*)));
    connect(modificatorContainerWidget, SIGNAL(parametersTabRequested()), this, SLOT(dispatchLastSelectedItemOnConfigurationEdited()));
    connect(modificatorContainerWidget, SIGNAL(displayOptionsRequested()), this, SLOT(onDisplayOptionsRequested()));
    connect(modificatorContainerWidget, SIGNAL(setTransparencyRequested(int)), this, SLOT(onSetTransparencyRequested(int)));
    connect(modificatorContainerWidget, SIGNAL(setRenderingModeRequested(int)), this, SLOT(onSetRenderingModeRequested(int)));
    connect(modificatorContainerWidget, SIGNAL(setColorRequested(const QColor&)), this, SLOT(onSetColorRequested(const QColor&)));
    connect(modificatorContainerWidget, SIGNAL(setMaterialRequested(const QString&)), this, SLOT(onSetMaterialRequested(const QString&)));

    // connect model visibility changes to the scene
    connect(modificatorModel, SIGNAL(componentVisibilityChanged(const QString&, bool)), this, SLOT(onComponentVisibilityChanged(const QString&, bool)));

    connectSignals();
    createMenus();
    setupDrawMenus();
    updateMenus();

    loadSettings();

    statusBar()->showMessage(tr("A context menu is available by right-clicking"));

    setMinimumSize(160, 160);

}


TIGLCreatorWindow::~TIGLCreatorWindow()
{
    delete stdoutStream;
    delete errorStream;
    delete modificatorModel;
}

void TIGLCreatorWindow::dragEnterEvent(QDragEnterEvent * ev)
{
    QList<QUrl> urls = ev->mimeData()->urls();
    foreach (QUrl url, urls) {
        if (!url.toLocalFile().isEmpty()) {
            QString suffix = QFileInfo(url.toLocalFile()).suffix();
            if (suffix == "xml" || suffix == "brep" || suffix == "stp" || suffix == "igs" || suffix == "mesh") {
                ev->accept();
            }
        }
    }
}

void TIGLCreatorWindow::dropEvent(QDropEvent *ev)
{
    QList<QUrl> urls = ev->mimeData()->urls();
    foreach (QUrl url, urls) {
        if (!url.toLocalFile().isEmpty()) {
            QString suffix = QFileInfo(url.toLocalFile()).suffix();
            if (suffix == "xml" || suffix == "brep" || suffix == "stp" || suffix == "igs" || suffix == "mesh") {
                ev->accept();
                // load file
                openFile(url.toLocalFile());
            }
        }
    }
}


void TIGLCreatorWindow::setInitialControlFile(const QString& filename)
{
    TIGLCreatorControlFile cf;
    if (cf.read(filename.toStdString().c_str()) == CF_SUCCESS) {
        if (cf.showConsole == CF_TRUE) {
            console->setVisible(true);
        }
        else if (cf.showConsole == CF_FALSE) {
            console->setVisible(false);
        }
        if (cf.showToolbars == CF_TRUE) {
            toolBar->setVisible(true);
            toolBarView->setVisible(true);
        }
        else if (cf.showToolbars == CF_FALSE) {
            toolBar->setVisible(false);
            toolBarView->setVisible(false);
        }
    }

}


void TIGLCreatorWindow::newFile()
{
    statusBar()->showMessage(tr("Invoked File|New"));
    TIGLCreatorNewFileDialog newFileDialog( this );
    if ( newFileDialog.exec() == QDialog::Accepted ){
        openNewFile(newFileDialog.getNewFileName());
    }
}

void TIGLCreatorWindow::open()
{
    QString        fileName;

    statusBar()->showMessage(tr("Invoked File|Open"));

    fileName = QFileDialog::getOpenFileName (    this,
                                                  tr("Open File"),
                                                myLastFolder,
                                                tr( "CPACS (*.xml);;"
                                                    "Other drawing types (*.brep *.igs *iges *.stp *.step *.mesh);;"
                                                    "BREP (*.brep);;"
                                                    "STEP (*.step *.stp);;"
                                                    "IGES (*.iges *.igs);;"
                                                    "STL  (*.stl);;"
                                                    "Hotsose Mesh (*.mesh);;"
                                                    "All (*)") );
    openFile(fileName);
}


void TIGLCreatorWindow::openScript()
{
    QString     fileName;

    statusBar()->showMessage(tr("Invoked File|Open Script"));

    fileName = QFileDialog::getOpenFileName (   this,
                                                tr("Open File"),
                                                myLastFolder,
                                                tr( "Choose your script (*)" ) );
    openScript(fileName);
}

void TIGLCreatorWindow::openScript(const QString& fileName)
{
    scriptEngine->openFile(fileName);
}

int TIGLCreatorWindow::dialogSaveBeforeClose()
{
    QMessageBox msgBox;
    msgBox.setText("Do you want to save the file before closing?");
    msgBox.setStandardButtons(QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel);
    msgBox.setDefaultButton(QMessageBox::Yes);

    return msgBox.exec();
}

void TIGLCreatorWindow::closeConfiguration()
{
    // Check whether there were changes in the configuration before asking if the user wants to save
    if (cpacsConfiguration && cpacsConfiguration->isConfigurationModifiedSinceLastSave()) {
        int selection = dialogSaveBeforeClose();

        if (selection == QMessageBox::Cancel) {
            return;
        }
        else if (selection == QMessageBox::Yes) {
            save();
        }
    }

    modificatorModel->setCPACSConfiguration(nullptr); // it will also reset the treeview
    treeWidget->refresh();
    if (cpacsConfiguration) {

        getScene()->deleteObjectsOfDocument(myDocId);
        delete cpacsConfiguration;
        cpacsConfiguration = nullptr;
    }
    setTiglWindowTitle(QString("TiGLCreator %1").arg(TIGL_MAJOR_VERSION));
    resetColorSaveButton(); // Reset the icon of the save button to show that the file has not been edited since the last save

    setCurrentFile("");
    undoStack->clear(); // when the document is closed, we remove all undo
    getScene()->GetShapeManager(myDocId).clear();
}

void TIGLCreatorWindow::setTiglWindowTitle(const QString &title, bool forceTitle)
{
    if (forceTitle) {
        QMainWindow::setWindowTitle(title);
        preferredTitle = title;
    }
    else if (preferredTitle.isEmpty()) {
        QMainWindow::setWindowTitle(title);
    }
}

void TIGLCreatorWindow::openRecentFile()
{
    auto *action = qobject_cast<QAction *>(sender());
    if (action) {
        openFile(action->data().toString());
    }
}

void TIGLCreatorWindow::openFile(const QString& fileName, const QString& config_uid)
{
    QString      fileType;
    QFileInfo    fileInfo;

    TIGLCreatorInputOutput::FileFormat format;
    TIGLCreatorInputOutput reader;
    bool triangulation = false;
    bool success;

    TIGLCreatorScopedCommand command(getConsole());
    Q_UNUSED(command);
    statusMessage(tr("Invoked File|Open"));

    if (!fileName.isEmpty()) {
        fileInfo.setFile(fileName);
        fileType = fileInfo.suffix();

        if (fileType.toLower() == tr("xml")) {
            TIGLCreatorDocument* config = new TIGLCreatorDocument(this, myDocId);


            TiglReturnCode tiglRet = config->openCpacsConfigurationFromFile(fileInfo.absoluteFilePath(), config_uid);
            if (tiglRet != TIGL_SUCCESS) {
                delete config;
                return;
            }
            delete cpacsConfiguration;
            cpacsConfiguration = config;

            modificatorModel->setCPACSConfiguration(cpacsConfiguration);
            treeWidget->refresh();

            connectConfiguration();
            updateMenus();
            success = true;
        }
        else {

            if (fileType.toLower() == tr("brep")) {
                format = TIGLCreatorInputOutput::FormatBREP;
            }
            if (fileType.toLower() == tr("step") || fileType.toLower() == tr("stp")) {
                format = TIGLCreatorInputOutput::FormatSTEP;
            }
            if (fileType.toLower() == tr("iges") || fileType.toLower() == tr("igs")) {
                format = TIGLCreatorInputOutput::FormatIGES;
            }
            if (fileType.toLower() == tr("stl")) {
                format = TIGLCreatorInputOutput::FormatSTL;
            }
            if (fileType.toLower() == tr("mesh")) {
                format = TIGLCreatorInputOutput::FormatMESH;
                triangulation = true;
            }
            if (triangulation) {
                success = reader.importTriangulation( fileInfo.absoluteFilePath(), format, *getScene(), myDocId );
            }
            else {
                success = reader.importModel ( fileInfo.absoluteFilePath(), format, *getScene(), myDocId );
            }
        }

        if (success) {
            setCurrentFile(fileName);
            myOCC->viewAxo();
            myOCC->fitAll();
        }
        else {
            displayErrorMessage("Error opening file " + fileName, "Error");
        }
    }
}

void TIGLCreatorWindow::reopenFile()
{
    if (currentFile.suffix().toLower() == tr("xml")){
        std::vector<std::string> displayedShapeNames = getScene()->GetShapeManager(myDocId).GetDisplayedShapeNames();

        modificatorModel->setCPACSConfiguration(nullptr);
        cpacsConfiguration->updateConfiguration();
        modificatorModel->setCPACSConfiguration(cpacsConfiguration);
        getScene()->deleteObjectsOfDocument(myDocId);
        for (const auto& name : displayedShapeNames) {
                    cpacsConfiguration->drawComponentByUID(QString::fromStdString(name));
        }
        treeWidget->refresh();
    }
    else {
        myScene->getContext()->EraseAll(Standard_False);
        openFile(currentFile.absoluteFilePath());
    }
}

std::string TIGLCreatorWindow::readFileContent(char* fileName)
{
    auto size = std::filesystem::file_size(fileName);
    std::string content(size, '\0');
    std::ifstream in(fileName);
    in.read(&content[0], size);

    return content;
}

void TIGLCreatorWindow::openNewFile(const QString& templatePath)
{
    QString      fileType;
    QFileInfo    fileInfo;

    TIGLCreatorInputOutput reader;
    bool triangulation = false;
    bool success;

    TIGLCreatorScopedCommand command(getConsole());
    Q_UNUSED(command);
    statusMessage(tr("Invoked File|Open New"));

    if (!templatePath.isEmpty()) {
        fileInfo.setFile(templatePath);
        fileType = fileInfo.suffix();

        if (fileType.toLower() == tr("xml")) {
            // Read CPACS template file content into string and open the CPACS configuration from that
            std::string cpacsFileContent = readFileContent(strdup((const char*)templatePath.toLatin1()));

            TIGLCreatorDocument* config = new TIGLCreatorDocument(this, myDocId);
            TiglReturnCode tiglRet = config->openCpacsConfigurationFromString(cpacsFileContent);
            if (tiglRet != TIGL_SUCCESS) {
                delete config;
                return;
            }
            delete cpacsConfiguration;
            cpacsConfiguration = config;

            modificatorModel->setCPACSConfiguration(cpacsConfiguration);
            treeWidget->refresh();

            connectConfiguration();
            updateMenus();
            success = true;
        }

        if (success) {
            myOCC->viewAxo();
            myOCC->fitAll();
        }
        else {
            displayErrorMessage("Error opening file " + templatePath, "Error");
        }
    }
}

void TIGLCreatorWindow::setCurrentFile(const QString& fileName)
{
    currentFile.setFile(fileName);
    delete watcher;
    watcher = new QFileSystemWatcher();

    if (currentFile.fileName() != "") {

        setTiglWindowTitle(QString("%2 - TiGLCreator")
                               .arg(QDir::toNativeSeparators(currentFile.absoluteFilePath())));

        watcher->addPath(currentFile.absoluteFilePath());
        QObject::connect(watcher, SIGNAL(fileChanged(QString)), openTimer, SLOT(start()));

        QSettings settings("DLR SC-HPC", "TiGLCreator");
        QStringList files = settings.value("recentFileList").toStringList();
        files.removeAll(fileName);
        files.prepend(fileName);
        while (files.size() > MaxRecentFiles) {
            files.removeLast();
        }

        settings.setValue("recentFileList", files);
        settings.setValue("lastFolder", myLastFolder);
        updateRecentFileActions();
        myLastFolder = currentFile.absolutePath();
    }
    else {
        setTiglWindowTitle(QString("TiGLCreator"));
    }
}

void TIGLCreatorWindow::loadSettings()
{
    QSettings settings("DLR SC-HPC", "TiGLCreator");

    bool showConsole = settings.value("show_console",QVariant(true)).toBool();
    bool showTree = settings.value("show_tree",QVariant(true)).toBool();
    bool showModificator = settings.value("show_modificator",QVariant(true)).toBool();

    bool floatConsole = settings.value("float_console",QVariant(false)).toBool();
    bool floatTree = settings.value("float_tree",QVariant(false)).toBool();
    bool floatModificator = settings.value("float_modificator",QVariant(false)).toBool();

    restoreGeometry(settings.value("MainWindowGeom").toByteArray());
    restoreState(settings.value("MainWindowState").toByteArray());

    consoleDockWidget->setVisible(showConsole);
    editorDockWidget->setVisible(showModificator);
    treeDockWidget->setVisible(showTree);

    consoleDockWidget->setFloating(floatConsole);
    editorDockWidget->setFloating(floatModificator);
    treeDockWidget->setFloating(floatTree);

    tiglCreatorSettings->loadSettings();
    settingsDialog->updateEntries();

    switch (tiglCreatorSettings->gridPlane()) {
    case TIGLCreatorSettings::GridPlane::XZ: myScene->gridXZ(); break;
    case TIGLCreatorSettings::GridPlane::YZ: myScene->gridYZ(); break;
    default:                                 myScene->gridXY(); break;
    }

    applySettings();
}

void TIGLCreatorWindow::saveSettings()
{
    QSettings settings("DLR SC-HPC", "TiGLCreator");

    bool showConsole = consoleDockWidget->isVisible();
    settings.setValue("show_console", showConsole);
    bool floatConsole = consoleDockWidget->isFloating();
    settings.setValue("float_console", floatConsole);

    bool showModificator = editorDockWidget->isVisible();
    settings.setValue("show_modificator", showModificator);
    bool floatModificator = editorDockWidget->isFloating();
    settings.setValue("float_modificator", floatModificator);

    bool showTree = treeDockWidget->isVisible();
    settings.setValue("show_tree", showTree);
    bool floatTree = treeDockWidget->isFloating();
    settings.setValue("float_tree", floatTree);

    settings.setValue("MainWindowGeom", saveGeometry());
    settings.setValue("MainWindowState", saveState());

    tiglCreatorSettings->storeSettings();
}

void TIGLCreatorWindow::applySettings()
{
    QColor col = tiglCreatorSettings->BGColor();
    myOCC->setBackgroundGradient(col.red(), col.green(), col.blue());
    getScene()->getContext()->SetIsoNumber(tiglCreatorSettings->numFaceUIsosForDisplay(), AIS_TOI_IsoU);
    getScene()->getContext()->SetIsoNumber(tiglCreatorSettings->numFaceVIsosForDisplay(), AIS_TOI_IsoV);
    getScene()->setFaceBoundariesEnabled(tiglCreatorSettings->drawFaceBoundaries());
    getScene()->getContext()->UpdateCurrentViewer();
    if (tiglCreatorSettings->debugBooleanOperations()) {
        qputenv("TIGL_DEBUG_BOP", "1");
    }
    else {
        deleteEnvVar("TIGL_DEBUG_BOP");
    }
    modificatorModel->updateProfilesDB(tiglCreatorSettings->profilesDBPath());
}

void TIGLCreatorWindow::changeSettings()
{
    settingsDialog->updateEntries();
    settingsDialog->show();
}


TIGLCreatorWidget* TIGLCreatorWindow::getViewer()
{
    return myOCC;
}


void TIGLCreatorWindow::exportDialog()
{
    QString     fileName;

    statusBar()->showMessage(tr("Invoked File|Export"));
    fileName = QFileDialog::getSaveFileName(this, tr("Export as..."), myLastFolder,
                                            tr("IGES Geometry (*.igs);;") +
                                            tr("STEP Geometry (*.stp);;") +
                                            tr("STL Triangulation (*.stl);;") +
                                            tr("BRep Geometry (*.brep);;") +
                                            tr("All (*)") );

    if (!fileName.isEmpty()) {
        TIGLCreatorScopedCommand command(getConsole());
        Q_UNUSED(command);
        exportFile(fileName);

        QFileInfo fileInfo;
        fileInfo.setFile(fileName);
        myLastFolder = fileInfo.absolutePath();
    }
}

bool TIGLCreatorWindow::exportFile(const QString &fileName)
{
    TIGLCreatorInputOutput::FileFormat format;
    QFileInfo fileInfo;

    fileInfo.setFile(fileName);
    QString fileType = fileInfo.suffix();
    if (fileType.toLower() == tr("brep") || fileType.toLower() == tr("rle")) {
        format = TIGLCreatorInputOutput::FormatBREP;
    }
    else if (fileType.toLower() == tr("step") || fileType.toLower() == tr("stp")) {
        format = TIGLCreatorInputOutput::FormatSTEP;
    }
    else if (fileType.toLower() == tr("iges") || fileType.toLower() == tr("igs")) {
        format = TIGLCreatorInputOutput::FormatIGES;
    }
    else if (fileType.toLower() == tr("stl")) {
        format = TIGLCreatorInputOutput::FormatSTL;
    }
    else {
        QString errorMsg = "Unknown export file format: \"" + fileType + "\"";
        LOG(ERROR) << errorMsg.toStdString() ;
        displayErrorMessage(errorMsg, "Export Error");
        return false;
    }

    TIGLCreatorInputOutput writer;
    return writer.exportModel ( fileInfo.absoluteFilePath(), format, getScene()->getContext());
}

void TIGLCreatorWindow::save()
{

    statusMessage(tr("Invoked File|Save"));

    if (currentFile.suffix().toLower() == "xml") {

        if (!cpacsConfiguration->isConfigurationModifiedSinceLastSave()) {
            LOG(WARNING) << " TIGLCreatorWindow::save(): Nothing to save, no changes since last save." << std::endl;
            return;
        }
        saveFile(currentFile.absoluteFilePath());
    }
    else if (currentFile.baseName() == "") { // if the file was generated from a template
        saveAs();
    }
    else {
        QString errorMsg = " TIGLCreatorWindow::save(): Saving format is unsupported.";
        LOG(ERROR) << errorMsg.toStdString();
        displayErrorMessage(errorMsg, "Save Error");
    }
}

void TIGLCreatorWindow::saveAs()
{
    if (!cpacsConfiguration) {
        LOG(WARNING) << " TIGLCreatorWindow::saveFile(): Nothing to save. " << std::endl;
        return;
    }

    statusMessage(tr("Invoked File|Save As"));

    // Use home path as default value for safety if myLastFolder was not set
    if (myLastFolder == "") {
        myLastFolder = QDir::homePath();
    }

    QString fileName =
        QFileDialog::getSaveFileName(this, tr("Save as..."), myLastFolder, tr("CPACS (*.xml);;") + tr("All (*)"));

    if (!fileName.isEmpty()) {

        if (!fileName.endsWith(".xml")) {
            QMessageBox msgBox;
            msgBox.setText("The extension of the given file name is not the CPACS standard extension type \".xml\".\nThis might lead to problems when the file is opened again.");
            msgBox.setInformativeText("Do you want to continue?");
            msgBox.setStandardButtons(QMessageBox::Yes | QMessageBox::No | QMessageBox::Retry);
            msgBox.setDefaultButton(QMessageBox::Retry);
            int selection = msgBox.exec();
            if (selection == QMessageBox::No) {
                return;
            }
            else if(selection == QMessageBox::Retry) {
                fileName = QFileDialog::getSaveFileName(this, tr("Save as..."),
                                                        myLastFolder, tr("CPACS (*.xml);;") + tr("All (*)"));
            }
            QFileInfo fileInfo;
            fileInfo.setFile(fileName);
        }

        TIGLCreatorScopedCommand command(getConsole()); // what is it for?
        Q_UNUSED(command);

        QFileInfo oldFilenameInfo = currentFile;
        bool fileSaved            = saveFile(fileName);
        cpacsConfiguration->SetLoadedConfigurationFileName(fileName);
    }
    return;
}

bool TIGLCreatorWindow::saveFile(QString fileName)
{

    if (!cpacsConfiguration || fileName == "") {
        LOG(WARNING) << " TIGLCreatorWindow::saveFile(): Nothing to save. " << std::endl;
        return false;
    }

    statusMessage(tr("Invoked File|Save File"));

    // retrieve the content of the current tixi handle
    TixiDocumentHandle tixiHandle = cpacsConfiguration->GetConfiguration().GetTixiDocumentHandle();
    std::string tixiContent;
    try {
        tixiContent = tixi::TixiExportDocumentAsString(tixiHandle);
    }
    catch (const tixi::TixiError& e) {
        QString errMsg = "TIGLCreatorWindow::saveFile() Something went wrong during exporting the file from tixi handler. "
                         "Tixi error message: \"" +
                         QString(e.what()) + "\". The file is not saved!";
        displayErrorMessage(errMsg, "Tixi error");
        return false;
    }

    // save the content into the current file
    QFile file(fileName);
    if (file.open(QFile::WriteOnly)) { // if file does not exist, open() try to create it
        delete watcher ; // to remove the current watcher and not call it this time
        watcher = nullptr;
        file.resize(0); // delete the content of the file
        QTextStream out(&file);
        out << tixiContent.c_str();
        file.close();
        setCurrentFile(fileName); // will reset the watcher
        cpacsConfiguration->configurationSaved(); // Resets modifiedSinceLastSave to check necessity of saving
        resetColorSaveButton(); // Reset the icon of the save button to show that the file has not been edited since the last save
        return true;
    }
    else {
        QString errMsg = "TIGLCreatorWindow::saveFile(): Error: Unable to write into the file \"" + fileName + "\"";
        displayErrorMessage(errMsg, "TiGL Error");
        return false;
    }
}

void TIGLCreatorWindow::setBackgroundImage()
{
    QString        fileName;
    QString        fileType;
    QFileInfo    fileInfo;

    statusBar()->showMessage(tr("Invoked File|Load Background Image"));

    fileName = QFileDialog::getOpenFileName (    this,
                                                  tr("Open Background Image"),
                                                myLastFolder,
                                                tr( "Images (*.jpg *.png *.gif *.bmp);;" ) );
    if (!fileName.isEmpty()) {
        fileInfo.setFile(fileName);
        fileType = fileInfo.suffix();

        if (fileType.toLower() == tr("bmp") || fileType.toLower() == tr("gif") || fileType.toLower() == tr("jpg") || fileType.toLower() == tr("png")) {
            myOCC->setBGImage(fileName);
        }
        else {
            displayErrorMessage(tr("Invalid image format!"),tr("TIGL Error"));
        }

    }
}

void TIGLCreatorWindow::about()
{
    QString text;
    QString tixiVersion(tixiGetVersion());
    QString tiglVersion(tiglGetVersion());
    QString cpacsVersion(tiglGetCPACSVersion());
    QString occtVersion = QString("%1.%2.%3").arg(OCC_VERSION_MAJOR).arg(OCC_VERSION_MINOR).arg(OCC_VERSION_MAINTENANCE);

    text =  "The <b>TiGLCreator</b> is based on the TiGL library and allows you to view, edit and create CPACS geometries. ";
    text += "TiGLCreator uses the following Open Source libraries:<br/><br/>";

    if (tiglVersion.contains("-r")) {
        QStringList list = tiglVersion.split("-r");
        QString ver = list[0];
        QString rev = list[1];

        tiglVersion = QString("%1-r%2").arg(ver).arg(makeLink(rev, QString("https://github.com/DLR-SC/tigl/commit/%1").arg(rev)));
    }

    text += makeLink("TiXI", "https://github.com/dlr-sc/tixi") + ": v" + tixiVersion + "<br/>";
    text += makeLink("CPACS", "https://github.com/dlr-sl/cpacs") + ": v" + cpacsVersion + "<br/>";
    text += makeLink("TiGL", "https://github.com/dlr-sc/tigl") + ": v" + tiglVersion + "<br/>";
    text += makeLink("OpenCASCADE", "https://www.opencascade.com/") + ": v" + occtVersion + "<br/><br/>";

    text += "Visit the TiGL project page at " + makeLink("https://github.com/DLR-SC/tigl", "https://github.com/dlr-sc/tigl")+ "<br/><br/>";

    text += "&copy; 2022 German Aerospace Center (DLR) ";

    QMessageBox::about(this, tr("About TiGLCreator"), text);
}

void TIGLCreatorWindow::aboutQt()
{
    statusBar()->showMessage(tr("Invoked Help|About Qt"));
    qApp->aboutQt();
}


void TIGLCreatorWindow::xyzPosition (Standard_Real X,
                                    Standard_Real Y,
                                    Standard_Real Z)
{
    QString aString;
    QTextStream ts(&aString);
    ts << X << "," << Y << "," << Z;
    //statusBar()->showMessage(aString); // do not bother user with x,y,z crap
}

void TIGLCreatorWindow::statusMessage (const QString& aMessage)
{
    statusBar()->showMessage(aMessage);
}


void TIGLCreatorWindow::displayErrorMessage (const QString& aMessage, const QString& aHeader = "TIGL Error")
{
    if (!suppressErrors) {
        TIGLCreatorErrorDialog dialog(this);
        dialog.setMessage(QString("<b>%1</b><br /><br />%2").arg(aHeader).arg(aMessage));
        dialog.setWindowTitle("Error");
        dialog.setDetailsText(logHistory->GetAllMessages());
        dialog.exec();
    }
}

void TIGLCreatorWindow::setSuppressErrorsEnabled(bool v)
{
    suppressErrors = v;
}

void TIGLCreatorWindow::connectConfiguration()
{
    if (!cpacsConfiguration) {
        return;
    }

    // Export functions
    connect(tiglExportFusedIgesAction, SIGNAL(triggered()), cpacsConfiguration, SLOT(exportFusedAsIges()));
    connect(tiglExportIgesAction, SIGNAL(triggered()), cpacsConfiguration, SLOT(exportAsIges()));
    connect(tiglExportFusedStepAction, SIGNAL(triggered()), cpacsConfiguration, SLOT(exportAsStepFused()));
    connect(tiglExportStepAction, SIGNAL(triggered()), cpacsConfiguration, SLOT(exportAsStep()));
    connect(tiglExportMeshedWingSTL, SIGNAL(triggered()), cpacsConfiguration, SLOT(exportMeshedWingSTL()));
    connect(tiglExportMeshedFuselageSTL, SIGNAL(triggered()), cpacsConfiguration, SLOT(exportMeshedFuselageSTL()));
    connect(tiglExportMeshedConfigSTL, SIGNAL(triggered(bool)), cpacsConfiguration, SLOT(exportMeshedConfigSTL()));
    connect(tiglExportMeshedWingVTK, SIGNAL(triggered()), cpacsConfiguration, SLOT(exportMeshedWingVTK()));
    connect(tiglExportMeshedWingVTKsimple, SIGNAL(triggered()), cpacsConfiguration, SLOT(exportMeshedWingVTKsimple()));
    connect(tiglExportMeshedFuselageVTK, SIGNAL(triggered()), cpacsConfiguration, SLOT(exportMeshedFuselageVTK()));
    connect(tiglExportMeshedConfigVTK, SIGNAL(triggered()), cpacsConfiguration, SLOT(exportMeshedConfigVTK()));
    connect(tiglExportMeshedConfigVTKNoFuse, SIGNAL(triggered()), cpacsConfiguration, SLOT(exportMeshedConfigVTKNoFuse()));
    connect(tiglExportWingColladaAction, SIGNAL(triggered()), cpacsConfiguration, SLOT(exportWingCollada()));
    connect(tiglExportFuselageColladaAction, SIGNAL(triggered()), cpacsConfiguration, SLOT(exportFuselageCollada()));
    connect(tiglExportConfigurationColladaAction, SIGNAL(triggered()), cpacsConfiguration, SLOT(exportConfigCollada()));
    connect(tiglExportFuselageBRepAction, SIGNAL(triggered()), cpacsConfiguration, SLOT(exportFuselageBRep()));
    connect(tiglExportWingBRepAction, SIGNAL(triggered()), cpacsConfiguration, SLOT(exportWingBRep()));
    connect(tiglExportFusedConfigBRep, SIGNAL(triggered()), cpacsConfiguration, SLOT(exportFusedConfigBRep()));
    connect(tiglExportWingCurvesBRepAction, SIGNAL(triggered()), cpacsConfiguration, SLOT(exportWingCurvesBRep()));
    connect(tiglExportFuselageCurvesBRepAction, SIGNAL(triggered()), cpacsConfiguration, SLOT(exportFuselageCurvesBRep()));

    connect(cpacsConfiguration, SIGNAL(documentUpdated(TiglCPACSConfigurationHandle)),
             this, SLOT(updateMenus()) );
}

void TIGLCreatorWindow::connectSignals()
{
    connect(newAction, SIGNAL(triggered()), this, SLOT(newFile()));
    connect(openAction, SIGNAL(triggered()), this, SLOT(open()));
    connect(openScriptAction, SIGNAL(triggered()), this, SLOT(openScript()));
    connect(closeAction, SIGNAL(triggered()), this, SLOT(closeConfiguration()));

    for (auto & recentFileAction : recentFileActions) {
        recentFileAction = new QAction(this);
        recentFileAction->setVisible(false);
        connect(recentFileAction, SIGNAL(triggered()),
                this, SLOT(openRecentFile()));
    }

    connect(saveAction, SIGNAL(triggered()), this, SLOT(save()));
    connect(saveAsAction, SIGNAL(triggered()), this, SLOT(saveAs()));
    connect(exportAction, SIGNAL(triggered()), this, SLOT(exportDialog()));
    connect(saveScreenshotAction, SIGNAL(triggered()), this, SLOT(makeScreenShot()));
    connect(setBackgroundAction, SIGNAL(triggered()), this, SLOT(setBackgroundImage()));
    connect(exitAction, SIGNAL(triggered()), this, SLOT(close()));
    connect(aboutAction, SIGNAL(triggered()), this, SLOT(about()));
    connect(aboutQtAction, SIGNAL(triggered()), this, SLOT(aboutQt()));
    connect(addSpotlightAction, SIGNAL(triggered()), this, SLOT(addSpotlight()));

    // Misc drawing actions
    connect(drawPointAction, SIGNAL(triggered()), this, SLOT(drawPoint()));
    connect(drawVectorAction, SIGNAL(triggered()), this, SLOT(drawVector()));


    // view->actions menu
    connect(fitAction, SIGNAL(triggered()), myOCC, SLOT(fitExtents()));
    connect(fitAllAction, SIGNAL(triggered()), myOCC, SLOT(fitAll()));
    //connect(zoomAction, SIGNAL(triggered()), myOCC, SLOT(fitArea()));
    connect(zoomAction, SIGNAL(triggered()),myOCC, SLOT(zoom()));
    connect(panAction, SIGNAL(triggered()), myOCC, SLOT(pan()));
    connect(rotAction, SIGNAL(triggered()), myOCC, SLOT(rotation()));
    connect(selectAction, SIGNAL(triggered()), myOCC, SLOT(selecting()));

    // select all is not present in any menu or bar
    addAction(selectAllAction);
    connect(selectAllAction, SIGNAL(triggered(bool)), myScene, SLOT(selectAll()));

    // view->grid menu
    connect(gridOnAction, SIGNAL(toggled(bool)), myScene, SLOT(toggleGrid(bool)));
    connect(gridXYAction, SIGNAL(triggered()), myScene, SLOT(gridXY()));
    connect(gridXZAction, SIGNAL(triggered()), myScene, SLOT(gridXZ()));
    connect(gridYZAction, SIGNAL(triggered()), myScene, SLOT(gridYZ()));
    connect(gridRectAction, SIGNAL(triggered()), myScene, SLOT(gridRect()));
    connect(gridCircAction, SIGNAL(triggered()), myScene, SLOT(gridCirc()));

    // Standard View
    connect(viewFrontAction, SIGNAL(triggered()), myOCC, SLOT(viewFront()));
    connect(viewBackAction, SIGNAL(triggered()), myOCC, SLOT(viewBack()));
    connect(viewTopAction, SIGNAL(triggered()), myOCC, SLOT(viewTop()));
    connect(viewBottomAction, SIGNAL(triggered()), myOCC, SLOT(viewBottom()));
    connect(viewLeftAction, SIGNAL(triggered()), myOCC, SLOT(viewLeft()));
    connect(viewRightAction, SIGNAL(triggered()), myOCC, SLOT(viewRight()));
    connect(viewAxoAction, SIGNAL(triggered()), myOCC, SLOT(viewAxo()));
    connect(viewGridAction, SIGNAL(triggered()), myOCC, SLOT(viewGrid()));
    connect(viewResetAction, SIGNAL(triggered()), myOCC, SLOT(viewReset()));
    connect(viewZoomInAction, SIGNAL(triggered()), myOCC, SLOT(zoomIn()));
    connect(viewZoomOutAction, SIGNAL(triggered()), myOCC, SLOT(zoomOut()));

    // Addition for creator

    // modificatorManager will emit a configurationEdited when he modifies the tigl configuration (for later)
    connect(modificatorModel, SIGNAL(configurationEdited()), this, SLOT(updateScene()));
    connect(modificatorModel, SIGNAL(configurationEdited()), this, SLOT(changeColorSaveButton()));
    connect(modificatorModel, SIGNAL(configurationEdited()), this, SLOT(dispatchLastSelectedItemOnConfigurationEdited()));
    connect(modificatorModel, SIGNAL(configurationEdited()), this, SLOT(updateMenus()));

    // modificatorModel rebuilds/destroys its CPACSTree whenever the tree is reset (e.g. on
    // closing/opening a configuration). Any cached raw pointer into the old tree, such as
    // lastSelectedTreeItem, would otherwise dangle, so clear it here.
    connect(modificatorModel, SIGNAL(modelReset()), this, SLOT(onModificatorModelReset()));

    connect(treeWidget, SIGNAL(newSelectedTreeItem(cpcr::CPACSTreeItem*)), modificatorModel, SLOT(dispatch(cpcr::CPACSTreeItem*)));
    connect(treeWidget, &CPACSTreeWidget::deleteSectionRequested, modificatorModel, &ModificatorModel::deleteSection);
    connect(treeWidget, SIGNAL(addSectionRequested(CPACSTreeView::Where,cpcr::CPACSTreeItem*)), modificatorModel, SLOT(onAddSectionRequested(CPACSTreeView::Where,cpcr::CPACSTreeItem*)));

    connect(showWireframeAction, SIGNAL(toggled(bool)), myScene, SLOT(wireFrame(bool)));
#if OCC_VERSION_HEX >= VERSION_HEX_CODE(6,7,0)
    connect(showReflectionLinesAction, SIGNAL(toggled(bool)), myScene, SLOT(setReflectionlinesEnabled(bool)));
#else
    showReflectionLinesAction->setVisible(false);
    showReflectionLinesAction->setEnabled(false);
#endif


    connect(openTimer, SIGNAL(timeout()), this, SLOT(reopenFile()));

    // The co-ordinates from the view
    connect( myOCC, SIGNAL(mouseMoved(Standard_Real,Standard_Real,Standard_Real)),
             this,   SLOT(xyzPosition(Standard_Real,Standard_Real,Standard_Real)) );


    connect( myOCC, SIGNAL(sendStatus(const QString)), this,  SLOT  (statusMessage(const QString)) );
    connect( myOCC, SIGNAL(initialized()), this, SIGNAL(windowInitialized()));

    connect( myOCC, &TIGLCreatorWidget::shapeSelected, treeWidget, &CPACSTreeWidget::setSelectedUID);
    connect( myOCC, &TIGLCreatorWidget::nonEditableShapeSelected, treeWidget, &CPACSTreeWidget::unsetSelectedUID);
    connect( myScene, &TIGLCreatorContext::shapeSelected, treeWidget, &CPACSTreeWidget::setSelectedUID);

    connect(stdoutStream, SIGNAL(sendString(QString)), console, SLOT(output(QString)));
    connect(errorStream , SIGNAL(sendString(QString)), console, SLOT(output(QString)));

    connect(logDirect.get(), SIGNAL(newMessage(QString)), console, SLOT(output(QString)));

    connect(scriptEngine, SIGNAL(scriptResult(QString)), console, SLOT(output(QString)));
    connect(scriptEngine, SIGNAL(scriptError(QString)), console, SLOT(outputError(QString)));
    connect(scriptEngine, SIGNAL(evalDone()), console, SLOT(endCommand()));
    connect(console, SIGNAL(onChange(QString)), scriptEngine, SLOT(textChanged(QString)));
    connect(console, SIGNAL(onCommand(QString)), scriptEngine, SLOT(eval(QString)));

    connect(settingsAction, SIGNAL(triggered()), this, SLOT(changeSettings()));

    connect(standardizeAction, SIGNAL(triggered()),this, SLOT(standardizeDialog()));

    //TODO: disable standardizeAction, until fixed (https://github.com/DLR-SC/tigl/issues/1202)
    standardizeAction->setEnabled(false);
    standardizeAction->setVisible(false);

    connect(settingsDialog, SIGNAL(settingsUpdated()), myScene, SLOT(applyGridSettings()));
    connect(myScene, SIGNAL(gridPlaneChanged(TIGLCreatorSettings::GridPlane)), settingsDialog, SLOT(updateEntries()));
}

void TIGLCreatorWindow::onComponentVisibilityChanged(const QString& uid, bool visible)
{
    if (!cpacsConfiguration) return;

    try {
        // find interactive objects for the given uid
        if (visible) {
            cpacsConfiguration->drawComponentByUID(uid);
        }
        else {
            auto& shapeManager = myScene->GetShapeManager(cpacsConfiguration->docId());
            if (shapeManager .HasShapeEntry(uid.toStdString())) {
                auto objs = shapeManager .GetIObjectsFromShapeName(uid.toStdString());
                for (auto& obj : objs) {
                    myScene->getContext()->Remove(obj, Standard_False);
                }
            }
            else {
                throw tigl::CTiglError("Component with UID " + uid.toStdString() + " not found in shape manager");
            }
        }
        myScene->getViewer()->Update();
    }
    catch (tigl::CTiglError& err) {
        displayErrorMessage("Error changing visibility of component with UID " + uid + ": " + err.what(), "Error");
    }
    catch (const Standard_Failure& err) {
        displayErrorMessage("Error changing visibility of component with UID " + uid + ": " + err.GetMessageString(), "Error");
    }
    catch (...) {
        displayErrorMessage("Error changing visibility of component with UID " + uid + ": unknown error.", "Error");
    }
}

void TIGLCreatorWindow::createMenus()
{
    for (auto & recentFileAction : recentFileActions) {
        recentFileMenu->addAction(recentFileAction);
    }
    updateRecentFileActions();
}

void TIGLCreatorWindow::updateRecentFileActions()
{
    QSettings settings("DLR SC-HPC", "TiGLCreator");
    QStringList files = settings.value("recentFileList").toStringList();

    int numRecentFiles = qMin(files.size(), (int)MaxRecentFiles);

    for (int i = 0; i < numRecentFiles; ++i) {
        QString text = tr("&%1 %2").arg(i + 1).arg(QFileInfo(files[i]).fileName());
        recentFileActions[i]->setText(text);
        recentFileActions[i]->setData(files[i]);
        recentFileActions[i]->setVisible(true);
    }
    for (int j = numRecentFiles; j < MaxRecentFiles; ++j) {
        recentFileActions[j]->setVisible(false);
    }

    recentFileMenu->setEnabled(numRecentFiles > 0);

    myLastFolder = settings.value("lastFolder").toString();
}

// dispatchLastSelectedItemOnConfigurationEdited is implemented later in this
// file with improved handling for group nodes (empty UID) and a stored
// lastSelectedTreeItem pointer. Keep that implementation and avoid the
// duplicate definition.

void TIGLCreatorWindow::updateMenus()
{
    // todo set this settings correctly for save and after .igs is opened
    int nWings = 0;
    int nFuselages = 0;
    int hand = 0;
    if (cpacsConfiguration) {
        hand = cpacsConfiguration->getCpacsHandle();
        if (hand > 0) {
            tiglGetWingCount(hand, &nWings);
            tiglGetFuselageCount(hand, &nFuselages);
        }
    }

    menuFuselages->setEnabled(nFuselages > 0);
    menuAircraft->setEnabled(nWings > 0 || nFuselages > 0);

    tiglMenu->setEnabled(hand>0);

    tiglExportMeshedFuselageSTL->setEnabled(nFuselages > 0);
    tiglExportMeshedFuselageVTK->setEnabled(nFuselages > 0);
    tiglExportMeshedFuselageVTKsimple->setEnabled(nFuselages > 0);
    tiglExportFuselageBRepAction->setEnabled(nFuselages > 0);
    tiglExportFuselageColladaAction->setEnabled(nFuselages > 0);
    tiglExportFuselageCurvesBRepAction->setEnabled(nFuselages > 0);

    tiglExportMeshedWingSTL->setEnabled(nWings > 0);
    tiglExportMeshedWingVTK->setEnabled(nWings > 0);
    tiglExportMeshedWingVTKsimple->setEnabled(nWings > 0);
    tiglExportWingBRepAction->setEnabled(nWings > 0);
    tiglExportWingColladaAction->setEnabled(nWings > 0);
    tiglExportWingCurvesBRepAction->setEnabled(nWings > 0);

    closeAction->setEnabled(hand > 0);

    int nRotorBlades = 0;
    int nRotors = 0;
    try {
        if (hand > 0) {
            tigl::CCPACSConfiguration& config = tigl::CCPACSConfigurationManager::GetInstance().GetConfiguration(hand);
            nRotorBlades = static_cast<int>(config.GetRotorBladeCount());
            nRotors = static_cast<int>(config.GetRotorCount());
        }
    }
    catch(tigl::CTiglError& ){}
    menuRotorcraft->setEnabled((nRotors > 0) || (nRotorBlades > 0));
    menuRotorBlades->setEnabled(nRotorBlades > 0);
    menuWings->setEnabled(nWings - nRotorBlades > 0);

    updateDrawMenuAvailability(menuAircraft, getPlaneDrawOptionsActions(), false);
    updateDrawMenuAvailability(menuWings, getWingDrawOptionsActions(), true);
    updateDrawMenuAvailability(menuFuselages, getFuselageDrawOptionsActions(), true);
    updateDrawMenuAvailability(menuRotorBlades, getRotorBladeDrawOptionsActions(), true);
    updateDrawMenuAvailability(menuRotorcraft, getRotorDrawOptionsActions(), true);
}

void TIGLCreatorWindow::closeEvent(QCloseEvent* event)
{
    // Check whether there were changes in the configuration before asking if the user wants to save
    if (cpacsConfiguration && cpacsConfiguration->isConfigurationModifiedSinceLastSave()) {
        int selection = dialogSaveBeforeClose();

        if (selection == QMessageBox::Cancel) {
            event->ignore();
            return;
        }
        else if (selection == QMessageBox::Yes) {
            save();
        }
    }
    saveSettings();
}

TIGLCreatorSettings& TIGLCreatorWindow::getSettings()
{
    return *tiglCreatorSettings;
}

Console* TIGLCreatorWindow::getConsole()
{
    return console;
}

void TIGLCreatorWindow::makeScreenShot()
{
    QString selectedFilter;
    QString fileName = QFileDialog::getSaveFileName(this, tr("Save Screenshot"), myLastFolder,
                                                    tr("PNG-Image (*.png);;") +
                                                    tr("JPEG-Image (*.jpg *.jpeg);;") +
                                                    tr("Windows-BMP-Image (*.bmp)"),
                                                    &selectedFilter);

    if (!fileName.isEmpty() && myOCC) {
        QString suffix = QFileInfo(fileName).suffix().toLower();
        if (!suffix.isEmpty() && suffix != "png" && suffix != "jpg" && suffix != "jpeg" && suffix != "bmp") {
            suffix.clear();
        }

        if (suffix.isEmpty()) {
            QString defaultExt = "png";
            if (selectedFilter.contains("*.jpg") || selectedFilter.contains("*.jpeg")) {
                defaultExt = "jpg";
            }
            else if (selectedFilter.contains("*.bmp")) {
                defaultExt = "bmp";
            }
            fileName += "." + defaultExt;
        }
        else if (suffix == "jpeg") {
            fileName = fileName.left(fileName.lastIndexOf('.')) + ".jpg";
        }
        else if (suffix != "png") {
            QString filterExt = "png";
            if (selectedFilter.contains("*.jpg") || selectedFilter.contains("*.jpeg")) {
                filterExt = "jpg";
            }
            else if (selectedFilter.contains("*.bmp")) {
                filterExt = "bmp";
            }
            if (suffix != filterExt) {
                QMessageBox::warning(this, tr("File Extension Mismatch"),
                    tr("You selected '%1' as the image format, but the filename ends with '.%2'. "
                       "The file will be saved using the format indicated by the extension '.%2'.").arg(selectedFilter, suffix));
            }
        }

        TIGLCreatorScreenshotDialog dialog(fileName, this);
        dialog.setQualityValue(80);
        dialog.setImageSize(myOCC->width(), myOCC->height());
        if (dialog.exec() != QDialog::Accepted) {
            return;
        }

        int width, height;
        dialog.getImageSize(width, height);
        if (!myOCC->makeScreenshot(fileName, dialog.getWhiteBGEnabled(), width, height, dialog.getQualityValue())) {
            displayErrorMessage("Error saving screenshot.", "Error");
        }
    }
}

void TIGLCreatorWindow::drawPoint()
{
    TIGLCreatorDrawVectorDialog dialog("Draw Point", this);
    dialog.setDirectionEnabled(false);

    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    gp_Pnt point = dialog.getPoint().Get_gp_Pnt();
    std::stringstream stream;
    stream << "(" << point.X() << ", " << point.Y() << ", " << point.Z() << ")";
    getScene()->displayPoint(point, stream.str().c_str(), InvalidDocumentId, Standard_True, 0, 0, 0, 1.);
}

void TIGLCreatorWindow::drawVector()
{
    TIGLCreatorDrawVectorDialog dialog("Draw Vector", this);

    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    gp_Pnt point = dialog.getPoint().Get_gp_Pnt();
    gp_Vec dir   = dialog.getDirection().Get_gp_Pnt().XYZ();
    std::stringstream stream;
    stream << "(" << point.X() << ", " << point.Y() << ", " << point.Z() << ")";
    getScene()->displayVector(point, dir, stream.str().c_str(), InvalidDocumentId, Standard_True, 0,0,0, 1.);
}


void TIGLCreatorWindow::updateScene() {
    myScene->deleteObjectsOfDocument(cpacsConfiguration->docId());
    cpacsConfiguration->drawConfiguration();
    cpacsConfiguration->configurationModifiedSinceLastSave();
}

// Color the icon of the save button to show that the file has been edited since the last save
void TIGLCreatorWindow::changeColorSaveButton() {
    saveAction->setIcon(QIcon(":/gfx/document-save-edited.png"));
}

// Reset the icon of the save button to show that the file has not been edited since the last save
void TIGLCreatorWindow::resetColorSaveButton() {
    saveAction->setIcon(QIcon(":/gfx/document-save.png"));
}

void TIGLCreatorWindow::addSpotlight()
{
    TIGLCreatorAddSpotlightDialog addSpotlightDialog(this);

    if (addSpotlightDialog.exec() != QDialog::Accepted) {
        return;
    }

    tigl::CTiglPoint pos = addSpotlightDialog.getPosition();
    tigl::CTiglPoint dir = addSpotlightDialog.getDirection();
    double concentration = addSpotlightDialog.getConcentration();

    lightSourceManager->addSpotlight(pos.x, pos.y, pos.z, dir.x, dir.y, dir.z, concentration);
}

/// This function is copied from QtCoreLib (>5.1)
/// and is not available in qt4
bool TIGLCreatorWindow::deleteEnvVar(const char * varName)
{
#if defined(_MSC_VER) && _MSC_VER >= 1400
    return _putenv_s(varName, "");
#elif (defined(_POSIX_VERSION) && (_POSIX_VERSION-0) >= 200112L) || defined(Q_OS_BSD4)
    // POSIX.1-2001 and BSD have unsetenv
    return unsetenv(varName) == 0;
#elif defined(Q_CC_MINGW)
    // On mingw, putenv("var=") removes "var" from the environment
    QByteArray buffer(varName);
    buffer += '=';
    return putenv(buffer.constData()) == 0;
#else
    // Fallback to putenv("var=") which will insert an empty var into the
    // environment and leak it
    QByteArray buffer(varName);
    buffer += '=';
    char *envVar = qstrdup(buffer.constData());
    return putenv(envVar) == 0;
#endif
}

void TIGLCreatorWindow::standardizeDialog()
{
    statusBar()->showMessage(tr("Invoked Edit|Standardize"));
    if (cpacsConfiguration == nullptr || cpacsConfiguration->getCpacsHandle() <= 0) {
        displayErrorMessage("No components to standardize", "TIGLCreatorError");
        return;
    }

    tigl::CCPACSConfiguration& config = cpacsConfiguration->GetConfiguration();
    StandardizeDialog newStdDialog(config, this);
    if (newStdDialog.exec() == QDialog::Accepted) {
        if (newStdDialog.isSelectedUIDAFuselage() || newStdDialog.isSelectedUIDAWing()) {
            modificatorModel->standardize(newStdDialog.getSelectedUID(), newStdDialog.useSimpleDecomposition());
        }
        else {
            modificatorModel->standardize(newStdDialog.useSimpleDecomposition());
        }
    }
}

void TIGLCreatorWindow::dispatchLastSelectedItemOnConfigurationEdited()
{
    if (!modificatorModel) return;
    if (!treeWidget) return;

    QString uid = treeWidget->getSelectedUID();
    cpcr::CPACSTreeItem* item = nullptr;

    if (!uid.isEmpty()) {
        auto idx = modificatorModel->getIdxForUID(uid.toStdString());
        if (idx.isValid()) {
            item = modificatorModel->getItem(idx);
        }
    }

    if (item == nullptr && lastSelectedTreeItem != nullptr) {
        item = lastSelectedTreeItem;
    }

    if (!item) return;
    modificatorModel->dispatch(item);
}

void TIGLCreatorWindow::onTreeSelectionChanged(cpcr::CPACSTreeItem* item)
{
    if (!treeWidget) {
        return;
    }
    lastSelectedTreeUID = treeWidget->getSelectedUID();
    // Only cache real tree items: on deselection nullptr (or an uninitialized
    // placeholder) is passed, and caching it would leave a stale/dangling fallback
    // for the display options and re-dispatch paths (#1419).
    lastSelectedTreeItem = (item && item->isInitialized()) ? item : nullptr;
}

void TIGLCreatorWindow::onModificatorModelReset()
{
    // The CPACSTree behind modificatorModel was just rebuilt/destroyed, so any previously
    // selected item is gone. Clear the cached pointer to avoid dangling references.
    lastSelectedTreeItem = nullptr;
    lastSelectedTreeUID.clear();

    // The display options widget caches the item as well. Nothing else clears it here:
    // QItemSelectionModel drops its selection on a model reset without emitting
    // selectionChanged(), so no dispatch() runs. Without this, opening another
    // configuration while the "Display Options" tab is active would leave the widget with a
    // pointer into the destroyed tree, which is dereferenced by it's slots  (#1419, #1404).
    if (modificatorContainerWidget) {
        modificatorContainerWidget->setDisplayOptionsFromItem(nullptr, nullptr, nullptr);

        // The active specialized widget (wing/fuselage/element/...) holds a raw reference into
        // the CCPACSConfiguration, which a config reload (e.g. undo/redo, or opening another
        // file) destroys and rebuilds from scratch. dispatchLastSelectedItemOnConfigurationEdited()
        // re-dispatches the current selection afterwards, but the tree selection is already gone
        // by the time this slot runs (same reason as above), so that re-dispatch can silently no-op.
        // Reset to the neutral "no selection" state so a stale widget can't be interacted with and
        // dereference the dangling reference (#1432).
        modificatorContainerWidget->setNoInterfaceWidget();
    }
}

void TIGLCreatorWindow::onDisplayOptionsRequested()
{
    cpcr::CPACSTreeItem* item = nullptr;
    QString uid = QString();
    if (treeWidget) {
        uid = treeWidget->getSelectedUID();
    }
    if (!uid.isEmpty() && modificatorModel) {
        auto idx = modificatorModel->getIdxForUID(uid.toStdString());
        if (idx.isValid()) {
            item = modificatorModel->getItem(idx);
        }
    }

    if (item == nullptr) {
        item = lastSelectedTreeItem;
    }

    modificatorContainerWidget->setDisplayOptionsFromItem(item, cpacsConfiguration, myScene);
}

void TIGLCreatorWindow::onSetTransparencyRequested(int v)
{
    if (myScene) {
        myScene->setTransparency(v);
    }
}

void TIGLCreatorWindow::onSetRenderingModeRequested(int mode)
{
    if (!myScene) {
        return;
    }
    if (mode == 0) {
        myScene->setObjectsWireframe();
    }
    else if (mode == 1) {
        myScene->setObjectsShading();
    }

}

void TIGLCreatorWindow::onSetColorRequested(const QColor &c)
{
    if (myScene){
        myScene->setObjectsColor(c);
    }
}

void TIGLCreatorWindow::onSceneDisplayAttributesChanged()
{
    cpcr::CPACSTreeItem* item = nullptr;
    QString uid;
    if (treeWidget) {
        uid = treeWidget->getSelectedUID();
    }
    if (!uid.isEmpty() && modificatorModel) {
        auto idx = modificatorModel->getIdxForUID(uid.toStdString());
        if (idx.isValid()) {
            item = modificatorModel->getItem(idx);
        }
    }

    if (item == nullptr) {
        item = lastSelectedTreeItem;
    }

    modificatorContainerWidget->updateDisplayOptionsIfActive(item, cpacsConfiguration, myScene);
}

void TIGLCreatorWindow::onSetMaterialRequested(const QString &m)
{
    if (!myScene) {
        return;
    }
    auto it = tiglMaterials::materialMap.find(m);
    if (it != tiglMaterials::materialMap.end()) {
        myScene->setObjectsMaterial(it->second);
    }
}


void TIGLCreatorWindow::populateDrawMenu(
    QMenu* menu,
    const std::vector<DrawOptionAction>& actions,
    bool needsUid)
{
    for (const auto& action : actions) {
        QAction* qa = new QAction(action.label, this);

        connect(qa, &QAction::triggered, this,
            [this, action, needsUid]() {
                QString uid;
                if (needsUid && treeWidget) {
                    uid = treeWidget->getSelectedUID();
                }
                if (action.isAvailable && !action.isAvailable(cpacsConfiguration, uid)) {
                    return;
                }
                action.handler(cpacsConfiguration, uid);
            });

        menu->addAction(qa);
    }
}

void TIGLCreatorWindow::updateDrawMenuAvailability(
    QMenu* menu,
    const std::vector<DrawOptionAction>& actions,
    bool needsUid)
{
    const QList<QAction*> menuActions = menu->actions();
    const int actionCount = menuActions.size() < static_cast<int>(actions.size())
        ? menuActions.size()
        : static_cast<int>(actions.size());

    QString uid;
    if (needsUid && treeWidget) {
        uid = treeWidget->getSelectedUID();
    }

    for (int i = 0; i < actionCount; ++i) {
        const DrawOptionAction& drawAction = actions[static_cast<size_t>(i)];
        const bool available = !drawAction.isAvailable || drawAction.isAvailable(cpacsConfiguration, uid);
        menuActions[i]->setVisible(available);
        menuActions[i]->setEnabled(available);
    }
}

void TIGLCreatorWindow::setupDrawMenus()
{
    // Aircraft (plane-level, no UID needed)
    populateDrawMenu(
        menuAircraft,
        getPlaneDrawOptionsActions(),
        false
    );

    // Wings
    populateDrawMenu(
        menuWings,
        getWingDrawOptionsActions(),
        true
    );

    // Fuselages
    populateDrawMenu(
        menuFuselages,
        getFuselageDrawOptionsActions(),
        true
    );

    // Rotor blades
    populateDrawMenu(
        menuRotorBlades,
        getRotorBladeDrawOptionsActions(),
        true
    );

    // Rotors
    populateDrawMenu(
        menuRotorcraft,
        getRotorDrawOptionsActions(),
        true
    );
}
