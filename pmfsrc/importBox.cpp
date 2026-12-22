//
//  This file is part of PMF (Poor Man's Flight), see README.PMF for details
//  Author: Gregor Leipelt (gregor@leipelt.de)
//

#include "importBox.h"
#include "getCodepage.h"
#include "helper.h"
#include "pmfdefines.h"
#include "gstuff.hpp"
#include <qlayout.h>
#include <QGridLayout>
#include <QGroupBox>
#include <gfile.hpp>
#include <gstuff.hpp>
#include <dbapiplugin.hpp>
#include <QMimeData>
#include <QSettings>
#include <QList>
#include <QScrollBar>

#include "multiImport.h"


#include <stdio.h>


#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#if QT_VERSION < QT_VERSION_CHECK(5,0,0)
//#   include <QUrlQuery>
#include <QUrl>
#endif


ImportBox::ImportBox(DSQLPlugin* pDSQL, QWidget *parent, GString currentSchema, GString currentTable, GString *prevDir, int hideSysTabs)
  :QDialog(parent) //, f("Charter", 48, QFont::Bold)
{
    if( !pDSQL ) return;
    m_pGDeb = NULL;

    m_iHideSysTables = hideSysTabs;
    m_sqlErc = 0;
    m_sqlErrTxt = "";
    this->currentSchema = currentSchema;
    this->currentTable = currentTable;



    m_pDSQL = new DSQLPlugin(*pDSQL);
    m_gstrPrevDir = prevDir;
    QGridLayout * grid = new QGridLayout( this );

    QDir qd;
    QString aPath = qd.homePath();
    //long ts = QDateTime::currentMSecsSinceEpoch();
    time_t now = time(0);

    #ifdef MAKE_VC
    m_strLogFile = GString(aPath)+"\\PMF_IMP_"+GString(now)+".LOG";
    m_strLogFile = m_strLogFile.change("/", "\\");
    #else
    m_strLogFile = GString(aPath)+"/.pmf6/PMF_IMP_"+GString(now)+".LOG";
    #endif


    ok = new QPushButton(this);
    ok->setDefault(true);
    cancel = new QPushButton(this);
    ok ->setText("Go!");
    cancel->setText("Exit");
    delLog = new QPushButton(this);
    delLog->setText("Remove ErrorLog");
    connect(ok, SIGNAL(clicked()), SLOT(OKClicked()));
    connect(cancel, SIGNAL(clicked()), SLOT(CancelClicked()));
    connect(delLog, SIGNAL(clicked()), SLOT(deleteErrLog()));

    //RadioButtons:
    typeGroup   = new QButtonGroup(this);
    importRB = new QRadioButton("Import", this);
    loadRB = new QRadioButton("Load", this);
    connect(importRB, SIGNAL(clicked()), this, SLOT(typeSelected()));
    connect(loadRB, SIGNAL(clicked()), this, SLOT(typeSelected()));
    importRB->setChecked(true);
    typeGroup->addButton(importRB);
    typeGroup->addButton(loadRB);
    optionsB = new QPushButton("Options");
    connect(optionsB, SIGNAL(clicked()), SLOT(optionsClicked()));
    if( pDSQL->getDBType() == DB2 || pDSQL->getDBType() == POSTGRES || pDSQL->getDBType() == MARIADB )  typeGroup->addButton(optionsB);
    else optionsB->hide();


    //RadioButtons:
    formGroup   = new QButtonGroup(this);
    ixfRB = new QRadioButton("IXF Format", this);
    delRB = new QRadioButton("DEL Format", this);
    wsfRB = new QRadioButton("WSF Format", this);
    csvRB = new QRadioButton("CSV Format", this);
    psqlRB = new QRadioButton("Compressed Data", this);
    formGroup->addButton(ixfRB);
    formGroup->addButton(delRB);
    formGroup->addButton(wsfRB);
    formGroup->addButton(psqlRB);





    actionGroup = new QButtonGroup(this);
    insRB = new QRadioButton("Insert into table", this);
    crtRB = new QRadioButton("Insert-Update table", this);
    updRB = new QRadioButton("Insert-Update table", this);
    replRB = new QRadioButton("Replace data", this);
    repCrRB = new QRadioButton("Create table (IXF only)", this);

    resetNoneRB = new QRadioButton("None", this );
    resetAllRB = new QRadioButton("All colums", this);
    resetAskRB = new QRadioButton("Ask", this);

    connect(insRB, SIGNAL(clicked()), this, SLOT(optionSelected()));
    connect(crtRB, SIGNAL(clicked()), this, SLOT(optionSelected()));
    connect(updRB, SIGNAL(clicked()), this, SLOT(optionSelected()));
    connect(replRB, SIGNAL(clicked()), this, SLOT(optionSelected()));
    connect(repCrRB, SIGNAL(clicked()), this, SLOT(optionSelected()));

    actionGroup->addButton(insRB);
    actionGroup->addButton(crtRB);
    actionGroup->addButton(updRB);
    actionGroup->addButton(replRB);
    actionGroup->addButton(repCrRB);
    actionGroup->addButton(csvRB);
    actionGroup->addButton(psqlRB);


    tableNameLE = new QLineEdit(this);
    fileNameDropZone =  new PmfDropZone(this);
    tableLB = new QListWidget(this);
    errorLB = new QTextBrowser(this);
    getFileB = new QPushButton("Select File", this);
    connect(getFileB, SIGNAL(clicked()), SLOT(getFileClicked()));
    connect(fileNameDropZone, SIGNAL(fileWasDropped()), SLOT(filesDropped()));

    schemaCB = new PmfSchemaCB(this);


    //defaults
    insRB->setChecked(true);
    ixfRB->setChecked(true);
    psqlRB->setEnabled(false);
    //View ErrorLog

    QLabel * info = new QLabel(this);
    QFont fontBold  = info->font();
    fontBold.setBold(true);
    info->setText("Drag&drop file(s) into field below or click 'Select File'");
    grid->addWidget(info, 0, 0, 1, 4);
    fileNameDropZone->setPlaceholderText("Drag&drop file(s) here");

    QLabel * hint = new QLabel("Hint: Importing/Loading from LOCAL drives works best.");
    hint->setStyleSheet("font-weight: bold;");
    grid->addWidget(hint, 1, 0, 1, 4);

    //Row 1
    grid->addWidget(fileNameDropZone, 2, 0, 1, 2);
    grid->addWidget(getFileB, 2, 2);

    //Row 2
    QGroupBox * typeGroupBox = new QGroupBox();
    QHBoxLayout *typeLayout = new QHBoxLayout;
    typeGroupBox->setTitle("Import or Load");
    typeLayout ->addWidget(importRB);
    typeLayout ->addWidget(loadRB);
    typeLayout ->addWidget(optionsB);
    typeGroupBox->setLayout(typeLayout);
    grid->addWidget(typeGroupBox, 3, 0, 1, 4);

    //Row 3
    QGroupBox * impGroupBox = new QGroupBox();
    QVBoxLayout *impLayout = new QVBoxLayout();
    impGroupBox->setLayout(impLayout);


    QGroupBox * formatGroupBox = new QGroupBox();
    QHBoxLayout *frmLayout = new QHBoxLayout;
    formatGroupBox->setTitle("File format");
    frmLayout->addWidget(ixfRB);
    frmLayout->addWidget(delRB);
    frmLayout->addWidget(wsfRB);
    if( pDSQL->getDBType() == POSTGRES )
    {
        frmLayout->addWidget(csvRB);
        frmLayout->addWidget(psqlRB);
    }
    formatGroupBox->setLayout(frmLayout);
    impLayout->addWidget(formatGroupBox);

    if( m_pDSQL->getDBType() == POSTGRES )
    {
        GString info = "CSV: Import a csv file, see 'Options' for details\nCompressed Data: Import file(s) exported by PMF";
        QLabel * infTxt = new QLabel(info);
        impLayout->addWidget(infTxt);
    }

    grid->addWidget(impGroupBox, 4, 0, 1, 4);

//    grid->addWidget(formatGroupBox, 4, 0, 1, 4);

    //Row 4
    QGroupBox * resetGenGroupBox = new QGroupBox();
    QHBoxLayout *genLayout = new QHBoxLayout;
    resetGenGroupBox->setTitle("Reset GENERATED ALWAYS columns");
    genLayout->addWidget(resetNoneRB);
    genLayout->addWidget(resetAllRB);    
    genLayout->addWidget(resetAskRB);
    resetNoneRB->setChecked(true);
    if( !hasGeneratedColumns() )
    {
        resetNoneRB->setEnabled(false);
        resetAllRB->setEnabled(false);
        resetAskRB->setEnabled(false);
    }
    resetGenGroupBox->setLayout(genLayout);
    grid->addWidget(resetGenGroupBox, 5, 0, 1, 4);

    //left

    grid->addWidget(new QLabel("(Right-click buttons for help)"), 6, 0);
    grid->addWidget(insRB, 7, 0);
    grid->addWidget(replRB, 8, 0);
    grid->addWidget(updRB, 9, 0);
    grid->addWidget(crtRB, 10, 0);
    grid->addWidget(repCrRB, 11, 0);
    grid->addWidget(tableNameLE, 12, 0);
    QLabel *tbInfo = new QLabel("<-Tablename is case-sensitive!");
    grid->addWidget(tbInfo, 12, 1);


    //right
    grid->addWidget(schemaCB, 6, 1, 1, 2);
    //grid->addWidget()
    grid->addWidget(tableLB, 7, 1, 5, 2);

    //bottom
    grid->addWidget(errorLB, 14, 0, 1, 4);

    QGroupBox * btGroupBox = new QGroupBox();
    QHBoxLayout *btLayout = new QHBoxLayout;
    btLayout->addWidget(ok);
    btLayout->addWidget(cancel);
    btLayout->addWidget(delLog);
    btGroupBox->setLayout(btLayout);
    grid->addWidget(btGroupBox, 15, 0, 1, 4);

    insRB->setChecked(true);
    tableNameLE->setEnabled(false);
    tableNameLE->setPlaceholderText("table to create (or select from list)");
    setWhatsThisText();

    grid->setRowStretch(7, 90);
    connect(schemaCB, SIGNAL(activated(int)), SLOT(schemaSelected(int)));


    deb(__FUNCTION__, "Ctor, calling fill");
    schemaCB->fill(pDSQL, currentSchema, hideSysTabs);
    aThread = NULL;
    tb = NULL;
    timer = new QTimer( this );
    connect( timer, SIGNAL(timeout()), this, SLOT(versionCheckTimerEvent()) );


    if( parent->height() > 780 ) this->resize(610, 780);
    else this->resize(610, 580);
    this->move(parent->x() + (parent->width() - width()) / 2,  parent->y() + (parent->height() - height()) / 2);

    fillLB(currentSchema, currentTable);

    m_pExpImpOptions = NULL;
    setButtons();
//  fillLB(tableNameSeq);
}
ImportBox::~ImportBox()
{
    //delete tb;
    delete ok;
    delete cancel;
    delete ixfRB;
    delete delRB;
    delete wsfRB;
    delete insRB;
    delete updRB;
    delete repCrRB;
    delete replRB;
    delete crtRB;
    delete tableLB;
    delete fileNameDropZone;
    delete tableNameLE;
    delete getFileB;
    delete formGroup;
    delete actionGroup;
    delete errorLB;
    delete delLog;
    delete schemaCB;
    delete timer;
    delete m_pDSQL;
    if( m_pExpImpOptions != NULL)delete m_pExpImpOptions;    
}

void ImportBox::setWhatsThisText()
{
    insRB->setWhatsThis("Insert data into existing table");
    crtRB->setWhatsThis("Create new table from IXF file. Enter table name below.");
    updRB->setWhatsThis("Existing rows will be updated, new rows inserted. A primary key is mandatory.");
    replRB->setWhatsThis("Replaces ALL data, EXISTING DATA WILL BE LOST.");
    repCrRB->setWhatsThis("(Re-)creates the table, EXISTING DATA WILL BE LOST. Enter table name below or select table from the right.");
}

void ImportBox::optionSelected()
{
    if( crtRB->isChecked() || repCrRB->isChecked() )
    {
        tableNameLE->setEnabled(true);
        tableLB->setEnabled(false);
    }
    else
    {
        tableNameLE->setEnabled(false);
        tableLB->setEnabled(true);
    }
}

void ImportBox::typeSelected()
{
    if( loadRB->isChecked())        
    {
        resetNoneRB->setEnabled(false);
        resetAllRB->setEnabled(false);
        resetAskRB->setEnabled(false);
        GString txt = "CAUTION!\n\nUsing LOAD can seriously damage the target table (and all its dependent tables).";
        txt += "\nUse this only if you really, really know what you are doing. ";
        txt += "\n\nAlso, when using LOAD, LOBs and XML data can only be read from the server side (!)";
        msg(txt);
        insRB->setEnabled(true);
        replRB->setEnabled(true);
        updRB->setEnabled(false);
        repCrRB->setEnabled(false);
        crtRB->setEnabled(false);
        if( updRB->isChecked() || repCrRB->isChecked() || crtRB->isChecked() )
        {
            msg("'Load' does not support UPDATE/CREATE/REPL.CREATE ");
            insRB->setChecked(true);
        }
    }
    else
    {
        resetNoneRB->setEnabled(true);
        resetAllRB->setEnabled(true);
        resetAskRB->setEnabled(true);
        insRB->setEnabled(true);
        replRB->setEnabled(true);
        updRB->setEnabled(true);
        repCrRB->setEnabled(true);
        crtRB->setEnabled(true);
    }
}

bool ImportBox::isHADRorLogArchMeth()
{
    if( m_pDSQL->getDBType() != DB2 ) return false;

    m_pDSQL->initAll("select * from SYSIBMADM.SNAPHADR");
    if( m_pDSQL->numberOfRows() ) return 1;
    GString res;
    DBAPIPlugin * pAPI = new DBAPIPlugin(m_pDSQL->getDBTypeName());
    pAPI->setGDebug(m_pGDeb);
    CON_SET conSet;
    m_pDSQL->currentConnectionValues(&conSet);

    //822 is SQLF_DBTN_LOGARCHMETH1 in sqlutil.h
    res = pAPI->getDbCfgForToken(conSet.Host, conSet.UID, conSet.PWD, conSet.DB, 822, 0);
    delete pAPI;
    if( res.upperCase() != "OFF" && res.length() ) return 1;
    return 0;
}

void ImportBox::optionsClicked()
{
    createExpImpOptions();
    m_pExpImpOptions->exec();
}

GString ImportBox::newCodePage(GString path)
{
#ifdef MAKE_VC
        if( Helper::fileIsUtf8(path) ) return "1208";
#else
        if( !Helper::fileIsUtf8(path) )return "1252";
#endif
    return "";
}

void ImportBox::callImport(GString fullPath)
{
    GString file;
    /*
    GString codePage = newCodePage(path);
    if( delRB->isChecked() && codePage.length())
    {
        getCodepage * foo = new getCodepage(this);
        foo->setValue(codePage);
        foo->exec();
        m_pExpImpOptions->setFieldValue(expImpOptions::TYP_DEL, "codepage=", foo->getValue());
    }
    */
    if( repCrRB->isChecked() )
    {
        if( QMessageBox::question(this, "PMF Import", "WARNING:\nThis will (Re-)create the table, existing data will be lost. Continue?", QMessageBox::Yes, QMessageBox::No) != QMessageBox::Yes ) return;
    }
    if( replRB->isChecked() )
    {
        if( QMessageBox::question(this, "PMF Import", "WARNING:\nExisting data will be lost. Continue?", QMessageBox::Yes, QMessageBox::No) != QMessageBox::Yes ) return;
    }
    if( !Helper::fileExists(fullPath))
    {
        msg("Invalid path / filename.");
        return;
    }
    fullPath = fullPath.translate('\\', '/');
    if(  !fullPath.length() || fullPath.occurrencesOf("/") == 0 )
    {
        msg("Specify path and filename.");
        return;
    }

    file = fullPath.subString(fullPath.lastIndexOf('/')+1, fullPath.length()).strip();
    if( !file.strip().length() )
    {
        msg("Filename missing or invalid. ");
        return;
    }
    int i, found = -1;
    if( !crtRB->isChecked() )
    {
        for( i=0; i<tableLB->count(); ++i)
        {
            if( tableLB->item(i)->isSelected() )
            {
                found = i;
                break;
            }
        }
    }
    if( crtRB->isChecked() && GString(tableNameLE->text()).length() == 0 )
    {
        msg("Specify table to create or select table");
        tableNameLE->setFocus();
        return;
    }

    GString tableName;
    if( found >= 0 ) tableName = currentSchema+"."+GString(tableLB->item(found)->text());        

    //Create table: tableName from LineEdit
    if( crtRB->isChecked() ) tableName = GString(tableNameLE->text());
    else if ( repCrRB->isChecked() )
    {
        if( tableNameLE->text().length() ) tableName = GString(tableNameLE->text());
    }

    if( !tableName.length() )
    {
        msg("No table name selected or specified.\nTo import, select existing table from the right; to create, enter table name below.");
        return;
    }

    if( QMessageBox::question(this, "PMF", "Importing into\n\n"+tableName+"\n\nContinue?", QMessageBox::Yes, QMessageBox::No) != QMessageBox::Yes ) return;
	deb("callImport", "resetting generated....");
	int rc = resetGeneratedCols();
	deb("callImport", "resetting generated, got err: "+GString(rc));
    if( rc ) return;
	deb("callImport", "resetting generated ok, calling import actual...");


    if( (m_pDSQL->getDBType() == POSTGRES && csvRB->isChecked()) || (m_pDSQL->getDBType() == DB2 && csvRB->isChecked()) )
    {
        //Import CSV		
        startCsvImport(IMP_FILE_CSV);
    }
    else if( m_pDSQL->getDBType() == POSTGRES && psqlRB->isChecked() )
    {
        if( importTypeFromFile(fullPath) == IMP_FILE_PSQL_ZIP ) readFromCompressedSource(fullPath);
        else startCsvImport(IMP_FILE_PSQL_OWN);
    }
    else
    {
        //Do threaded import
        deb("callImport", "Starting thread...");
        timer->start( 200 );
        aThread = new ImportThread;
        tb = new ThreadBox( this, "Please wait...", "Importing", m_pDSQL->getDBTypeName() );
        tb->setThread(aThread);
        aThread->setOwner( this );
        aThread->setBox(tb);
        aThread->start();
        deb("callImport", "Starting thread...done");
        GStuff::dormez(300);
        deb("callImport", "calling exec");
        tb->exec();
        deb("callImport", "exec done");
    }
}

void ImportBox::keyPressEvent(QKeyEvent *event)
{
    switch (event->key())
    {
        case Qt::Key_Escape:
            this->close();


    }
}

void ImportBox::closeEvent(QCloseEvent * event)
{
    QFile f(m_strLogFile);
    if( f.size() > 0)
    {
        //if( QMessageBox::question(this, "Import", "Delete Logfile?", QMessageBox::Yes, QMessageBox::No) == QMessageBox::Yes )
        {
            remove(m_strLogFile);
        }
    }
    event->accept();
}


void ImportBox::displayLog()
{

    if( loadRB->isChecked() && !m_sqlErc )
    {
        runLoadChecks();
    }
    errorLB->update();

    GString errTxt;
    //if( m_sqlErc )

    QFile f(m_strLogFile);
    if( f.size() > 1000000)
    {
        GString msg;
        if( m_sqlErc ) msg = "There were errors.\n";
        else msg = "Import was successful.\n";
        msg += "Logfile is in "+m_strLogFile+" and it is too big to show ("+GString((unsigned long)f.size()/1000000)+"MB), please check it manually.";
        msg += "\n\nHint: Closing this dialog will remove the logfile.";
        errorLB->setText(msg);
        return;
    }
    errTxt += "Please wait, checking for LogFile...\n";
    errTxt += "   ****  LogFile: "+m_strLogFile+"  ****\n";
    errTxt += "ErrorCode: "+GString(m_sqlErc)+"\n";
    errTxt += m_sqlErrTxt+"\n";

    errorLB->blockSignals( true );
    if( f.open(QIODevice::ReadOnly) )
    {
        QTextStream t( &f );
        errTxt += t.readAll();
        f.close();
    }
    else errTxt = "   Seems OK, no LogFile was created.\n";
    errorLB->blockSignals( false );

    GString hints = "Some general hints if Import or Load failed:\n\n";
    hints += "- Try to import from a LOCAL drive\n";
    hints += "- Files over 4GB will usually fail.\n";
    hints += "- LOAD: LOBs and XMLs must be on a local drive on the SERVER!\n";
    hints += "  LOAD with LOBs and XMLs from a client will NOT work.";
    errorLB->setText(m_importMsg+"\n"+ errTxt);
    errorLB->verticalScrollBar()->setValue(errorLB->verticalScrollBar()->maximum());
    //else errorLB->addItem("   No error was returned.");
    if( m_sqlErc )
    {
        QMessageBox::information(this, "pmf", hints);
    }
	errorLB->verticalScrollBar()->setValue(errorLB->verticalScrollBar()->maximum());
}
void ImportBox::versionCheckTimerEvent()
{
    deb("ImportBox", "versionCheckTimerEvent");
    if( !aThread ) return;
    if( !aThread->isAlive() )
    {
        if( tb )
        {
            deb("ImportBox", "versionCheckTimerEvent, closing tb...");
            tb->close();
            deb("ImportBox", "versionCheckTimerEvent, closing tb...done");
        }
        displayLog();
        timer->stop();
    }
}

void ImportBox::ImportThread::run()
{
   myImport->startImport();
   // myImport->runSqlInserts();
}

void ImportBox::OKClicked()
{
    if( m_impFileSeq.numberOfElements() == 0  )
    {
        msg("Select file(s) to import");
        return;
    }
    if( m_pExpImpOptions == NULL)
    {
        createExpImpOptions();
    }

    if( isHADRorLogArchMeth() && loadRB->isChecked() )
    {
        int err = 0;
        if( m_pExpImpOptions != NULL )
        {
            if( m_pExpImpOptions->getFieldValue(ExpImpOptions::TYP_LOAD, "to ").length() == 0 || m_pExpImpOptions->getCheckBoxValue(ExpImpOptions::TYP_LOAD, "copy yes") == 0 )
            {
                err = 1;
            }
        }
        else err = 1;
        if( err )
        {
            Helper::msgBox(this, "pmf", "This appears to be a HADR system or LOGARCHMETH1 is enabled.\nOpen 'Options', check 'COPY YES' and set a path.");
            return;
        }
    }
    remove(m_strLogFile);
    //Do not call setComboBoxesFromFile(), this would override user's choice of target table
    if( m_impFileSeq.numberOfElements() == 1 )
    {
        callImport(m_impFileSeq.elementAtPosition(1));
    }
    else
    {
        for(int i = 1; i <= (int)m_impFileSeq.numberOfElements(); ++i)
        {
            GString file = m_impFileSeq.elementAtPosition(i);
            setComboBoxesFromFile(file);
            fileNameDropZone->setText(file);
            callImport(file);
        }
        fileNameDropZone->clearFileList();
        m_impFileSeq.removeAll();
    }
    QSettings settings(_CFG_DIR, "pmf6");
    QString path = GStuff::pathFromFullPath(fileNameDropZone->text());
    settings.setValue("importPath", path);
    setImportOptionsEnabled(true);
}

void ImportBox::createExpImpOptions()
{    
    CON_SET conSet;
    m_pDSQL->currentConnectionValues(&conSet);
    if( m_pExpImpOptions ) delete m_pExpImpOptions;
    if( importRB->isChecked() )
    {
        if( m_pDSQL->getDBType() == MARIADB ) m_pExpImpOptions = new ExpImpOptions(this, ExpImpOptions::MODE_MARIADB, &conSet, m_pDSQL);
        else m_pExpImpOptions = new ExpImpOptions(this, ExpImpOptions::MODE_IMPORT, &conSet, m_pDSQL);
    }
    else if( loadRB->isChecked() )
    {
        if( isHADRorLogArchMeth() )m_pExpImpOptions = new ExpImpOptions(this, ExpImpOptions::MODE_LOAD_HADR, &conSet, m_pDSQL);
        else m_pExpImpOptions = new ExpImpOptions(this, ExpImpOptions::MODE_LOAD, &conSet, m_pDSQL);
    }
}

GString ImportBox::getTargetTable()
{
    signed int found = -1;
    if( !crtRB->isChecked() )
    {
        for( int i = 0; i < tableLB->count(); ++i )
        {
            if( tableLB->item(i)->isSelected() )
            {
                found = i;
                break;
            }
        }
    }
    //tableName from ListBox selection
    GString tableName;
    if( found >= 0 && m_pDSQL->getDBType() == MARIADB ) tableName = currentSchema+"."+GString(tableLB->item(found)->text());
    else if( found >= 0 ) tableName = "\""+currentSchema+"\".\""+GString(tableLB->item(found)->text())+"\"";
    return tableName;
}

void ImportBox::startImport()
{
    if( m_pDSQL->getDBType() == MARIADB ) startMariadbImport();
    else startDB2Import();
}

void ImportBox::startMariadbImport()
{
    GString tableName = getTargetTable();
    GString fullPath = fileNameDropZone->text();
    GString delim = m_pExpImpOptions->getFieldValue(ExpImpOptions::TYP_MARIA, "Delimiter");
    GString lineTerm = m_pExpImpOptions->getFieldValue(ExpImpOptions::TYP_MARIA, "LineTermination");
    if( !delim.strip().length() ) delim = "@PMF_SEP@";
    if( !lineTerm.strip().length() ) lineTerm = "@PMF_LINE_END@";
    GString cmd = "LOAD DATA INFILE '"+fullPath+"' INTO TABLE "+tableName+" FIELDS TERMINATED BY '"+delim+"' LINES TERMINATED BY '"+lineTerm+"'";
    printf("CMD: %s\n", (char*) cmd);
    m_sqlErrTxt = m_pDSQL->initAll(cmd);
    if( m_sqlErrTxt.length()) writeLog("Error: "+m_sqlErrTxt);
    else writeLog("Seems OK");
    return;
}

void ImportBox::startCsvImport(IMPORT_TYPE impType)
{
    deb("startPGSQLImport2", "start");
    GString tableName = getTargetTable();
    //tableName = GStuff::decorateTabName(tableNameLE->text());
    PmfTable pmfTable =  PmfTable(m_pDSQL, tableName);
    if( !tableName.length() ) return;
    GString path, file, fullPath;
    fullPath = fileNameDropZone->text();
    file = fullPath;

    #ifdef MAKE_VC
    fullPath = fullPath.translate('/', '\\');
    path = path.translate('/', '\\');
    file = file.translate('/', '\\');
    if( fullPath.occurrencesOf('\\') > 0 ) path = fullPath.subString(1,fullPath.lastIndexOf('\\'));
    else path = "";
    #else
    if( fullPath.occurrencesOf('/') > 0 ) path = fullPath.subString(1,fullPath.lastIndexOf('/'));
    else path = "";
    #endif

    *m_gstrPrevDir = path;

    deb("startPGSQLImport", "read options ...");
    GString delim = m_pExpImpOptions->getFieldValue(ExpImpOptions::TYP_CSV, "Delimiter");
    int commitCount = m_pExpImpOptions->getFieldValue(ExpImpOptions::TYP_CSV, "CommitCount").asInt();
    int byteaAsFile = m_pExpImpOptions->getCheckBoxValue(ExpImpOptions::TYP_CSV, "ByteaFiles");
    int xmlAsFile = m_pExpImpOptions->getCheckBoxValue(ExpImpOptions::TYP_CSV, "XmlFiles");
    int textAsFile = m_pExpImpOptions->getCheckBoxValue(ExpImpOptions::TYP_CSV, "TextFiles");
    int header = m_pExpImpOptions->getCheckBoxValue(ExpImpOptions::TYP_CSV, "Header");
    deb("startPGSQLImport", "read options ok");
    if( !delim.strip().length() ) delim ="|";



    if( !GFile::fileExists(file) )
    {
        writeLog("Cannot open "+file+". If the file exists, maybe try running PMF as Admin or root?");
		displayLog();
		m_sqlErc = 1;
        return;
    }
    QProgressDialog qpd("Importing rows...", "Cancel", 0, 1, this);
    qpd.setWindowModality(Qt::WindowModal);
    qpd.setMinimumDuration(1);
    qpd.show();
    qpd.setValue(1);

    GString labelText;

    qpd.setWindowTitle("Counting rows...");

	deb("startPGSQLImport", "open file: "+file);
    GFile f(file, GF_NOCREATE, m_pGDeb);
    deb("startPGSQLImport", "open file ok");
    GString line;
	deb("startPGSQLImport", "Initializing QProgressDialog...");
    qpd.setMinimumWidth(400);
	deb("startPGSQLImport", "setting qpd lineCount: "+GString(f.lines()));
    qpd.setRange(0, f.lines());
    qpd.setWindowTitle("CSV Import");
    qpd.repaint();
	deb("startPGSQLImport", "removing log file: "+m_strLogFile);
    remove(m_strLogFile);
	deb("startPGSQLImport", "lines in file: "+GString(f.lines()));
    if( f.lines() == 0 )
    {
        writeLog("No lines to import in file "+file);
        qpd.close();
		displayLog();
		m_sqlErc = 1;
        return;
    }

    GString cmd, err;
    deb("startPGSQLImport", "start read...");
    line = f.initLineCrs();
    int count = 0;
    int fullCount = 0;
    if( header )
    {
        if( f.lines() == 1 )
        {
            writeLog("No lines to import in file "+file);
            qpd.close();
			displayLog();
			m_sqlErc = 1;
            return;
        }
        f.nextLineCrs();
    }
    if( impType == IMP_FILE_CSV )
    {
        if( runCsvChecks(&pmfTable, line, delim) == 2 )f.nextLineCrs();
        if( runCsvChecks(&pmfTable, line, delim) == 1 )
        {
            writeLog("First line: Cannot import: Number of columns in file do not match columns");
            displayLog();
            m_sqlErc = 1;
            return;
        }
    }

    if( commitCount > 0 ) err = m_pDSQL->initAll("BEGIN");
    labelText = "Imported "+GString(count)+" of "+GString(f.lines());
    while( 1 )
    {
        line = f.lineAtCrs().stripTrailing('\n');
        fullCount++;
        if( line == "PMF_BASE64_Export" )
        {
            if( !f.nextLineCrs() ) break;
            line = f.lineAtCrs().stripTrailing('\n');
            fullCount++;
        }

        if( m_pDSQL->getDBType() == POSTGRES )
        {

            if( impType == IMP_FILE_CSV ) cmd = createPgsqlCsvInsertCmd(path, &pmfTable, line, delim, byteaAsFile, xmlAsFile, textAsFile);
            else if( impType == IMP_FILE_PSQL_OWN )
            {
                GFile inFile(line, GF_NOCREATE, m_pGDeb);
                GString data = inFile.getLine(1);
                cmd = createPgsqlOwnInsertCmd(&pmfTable, data);
            }
            printf("CMS: %s\n", (char*) cmd);
        }
        else cmd = createDb2CsvInsertCmd(&pmfTable, line, delim, byteaAsFile, xmlAsFile);        
        if( cmd == ERR_COL_NUMBER )
        {
            writeLog("Record #"+GString(fullCount)+" cannot be imported: Wrong number of columns");
			m_sqlErc = 1;
            if( !f.nextLineCrs() ) break;
            continue;
        }
        err = m_pDSQL->initAll(cmd);
        if( err.length() ) 
		{
			writeLog("Record #"+GString(fullCount)+" cannot be imported: "+err);
			m_pDSQL->initAll("ROLLBACK");			
			m_pDSQL->initAll("BEGIN");
			m_sqlErc = 1;
		}
        count++;

        if( count >= commitCount && commitCount > 0 )
        {            
            err = m_pDSQL->initAll("COMMIT");			
            m_pDSQL->initAll("BEGIN");
			if( m_pDSQL->sqlCode() ) writeLog("Committed "+GString(count)+" transactions, error: "+err);
			else writeLog("Committed "+GString(count)+" transactions");
			count = 0;
        }
        labelText = "Processed "+GString(fullCount)+" of "+GString(f.lines())+" records";
        if( fullCount < 100 || !(fullCount % 10) )
		{
			qpd.setLabelText(labelText);
			qpd.setValue(fullCount);
		}
        //qpd.setLabelText(labelText);
        //qpd.setValue(count);
        qpd.repaint();
        if( qpd.wasCanceled() )
        {
            break;
        }

        if( !f.nextLineCrs() ) break;
    }
    qpd.close();
    if( commitCount > 0 ) err = m_pDSQL->initAll("COMMIT");
	writeLog("Processed "+GString(fullCount)+" of "+GString(f.lines())+" records");
	displayLog();
}
/*
void ImportBox::startPsqlOwnImport(IMPORT_TYPE impType)
{

    deb("startPsqlOwnImport", "start");
    GString tableName = getTargetTable();
    //tableName = GStuff::decorateTabName(tableNameLE->text());
    PmfTable pmfTable =  PmfTable(m_pDSQL, tableName);
    if( !tableName.length() ) return;
    GString path, file, fullPath;
    fullPath = fileNameDropZone->text();
    file = fullPath;

    #ifdef MAKE_VC
    fullPath = fullPath.translate('/', '\\');
    path = path.translate('/', '\\');
    file = file.translate('/', '\\');
    if( fullPath.occurrencesOf('\\') > 0 ) path = fullPath.subString(1,fullPath.lastIndexOf('\\'));
    else path = "";
    #else
    if( fullPath.occurrencesOf('/') > 0 ) path = fullPath.subString(1,fullPath.lastIndexOf('/'));
    else path = "";
    #endif

    *m_gstrPrevDir = path;

    deb("startPsqlOwnImport", "read options ...");
    GString delim = m_pExpImpOptions->getFieldValue(ExpImpOptions::TYP_CSV, "Delimiter");
    int commitCount = m_pExpImpOptions->getFieldValue(ExpImpOptions::TYP_CSV, "CommitCount").asInt();
    int byteaAsFile = m_pExpImpOptions->getCheckBoxValue(ExpImpOptions::TYP_CSV, "ByteaFiles");
    int xmlAsFile = m_pExpImpOptions->getCheckBoxValue(ExpImpOptions::TYP_CSV, "XmlFiles");
    int textAsFile = m_pExpImpOptions->getCheckBoxValue(ExpImpOptions::TYP_CSV, "TextFiles");
    int header = m_pExpImpOptions->getCheckBoxValue(ExpImpOptions::TYP_CSV, "Header");
    deb("startPsqlOwnImport", "read options ok");
    if( !delim.strip().length() ) delim ="|";


    if( !GFile::fileExists(file) )
    {
        writeLog("Cannot open "+file+". If the file exists, maybe try running PMF as Admin or root?");
        displayLog();
        m_sqlErc = 1;
        return;
    }
    QProgressDialog qpd("Importing rows...", "Cancel", 0, 1, this);
    qpd.setWindowModality(Qt::WindowModal);
    qpd.setMinimumDuration(1);
    qpd.show();
    qpd.setValue(1);

    GString labelText;

    qpd.setWindowTitle("Counting rows...");

    deb("startPsqlOwnImport", "open file: "+file);
    GFile f(file, GF_NOCREATE, m_pGDeb);
    deb("startPsqlOwnImport", "open file ok");
    GString line;
    deb("startPsqlOwnImport", "Initializing QProgressDialog...");
    qpd.setMinimumWidth(400);
    deb("startPsqlOwnImport", "setting qpd lineCount: "+GString(f.lines()));
    qpd.setRange(0, f.lines());
    qpd.setWindowTitle("CSV Import");
    qpd.repaint();
    deb("startPsqlOwnImport", "removing log file: "+m_strLogFile);
    remove(m_strLogFile);
    deb("startPsqlOwnImport", "lines in file: "+GString(f.lines()));
    if( f.lines() == 0 )
    {
        writeLog("No lines to import in file "+file);
        qpd.close();
        displayLog();
        m_sqlErc = 1;
        return;
    }

    GString cmd, err;
    deb("startPsqlOwnImport", "start read...");
    line = f.initLineCrs();
    int count = 0;
    int fullCount = 0;
    if( header )
    {
        if( f.lines() == 1 )
        {
            writeLog("No lines to import in file "+file);
            qpd.close();
            displayLog();
            m_sqlErc = 1;
            return;
        }
        f.nextLineCrs();
    }
    if( runCsvChecks(&pmfTable, line, delim) == 2 )f.nextLineCrs();
    if( runCsvChecks(&pmfTable, line, delim) == 1 )
    {
        writeLog("First line: Cannot import: Number of columns in file do not match columns");
        displayLog();
        m_sqlErc = 1;
        return;
    }
    if( commitCount > 0 ) err = m_pDSQL->initAll("BEGIN");
    labelText = "Imported "+GString(count)+" of "+GString(f.lines());
    while( 1 )
    {
        line = f.lineAtCrs().stripTrailing('\n');
        fullCount++;
        if( m_pDSQL->getDBType() == POSTGRES) cmd = createPgsqlCsvInsertCmd(impType, &pmfTable, line, delim, byteaAsFile, xmlAsFile, textAsFile, path);
        else cmd = createDb2CsvInsertCmd(&pmfTable, line, delim, byteaAsFile, xmlAsFile);
        if( cmd == ERR_COL_NUMBER )
        {
            writeLog("Record #"+GString(fullCount)+" cannot be imported: Wrong number of columns");
            m_sqlErc = 1;
            if( !f.nextLineCrs() ) break;
            continue;
        }
        err = m_pDSQL->initAll(cmd);
        if( err.length() )
        {
            writeLog("Record #"+GString(fullCount)+" cannot be imported: "+err);
            m_pDSQL->initAll("ROLLBACK");
            m_pDSQL->initAll("BEGIN");
            m_sqlErc = 1;
        }
        count++;

        if( count >= commitCount && commitCount > 0 )
        {
            err = m_pDSQL->initAll("COMMIT");
            m_pDSQL->initAll("BEGIN");
            if( m_pDSQL->sqlCode() ) writeLog("Committed "+GString(count)+" transactions, error: "+err);
            else writeLog("Committed "+GString(count)+" transactions");
            count = 0;
        }
        labelText = "Processed "+GString(fullCount)+" of "+GString(f.lines())+" records";
        if( fullCount < 100 || !(fullCount % 10) )
        {
            qpd.setLabelText(labelText);
            qpd.setValue(fullCount);
        }
        //qpd.setLabelText(labelText);
        //qpd.setValue(count);
        qpd.repaint();
        if( qpd.wasCanceled() )
        {
            break;
        }

        if( !f.nextLineCrs() ) break;
    }
    qpd.close();
    if( commitCount > 0 ) err = m_pDSQL->initAll("COMMIT");
    writeLog("Processed "+GString(fullCount)+" of "+GString(f.lines())+" records");
    displayLog();
}
*/


//Unused but nicely threaded
void ImportBox::startPGSQLImport()
{


	
	deb("startPGSQLImport", "start");
    GString tableName = getTargetTable();
    //tableName = GStuff::decorateTabName(tableNameLE->text());
    PmfTable pmfTable =  PmfTable(m_pDSQL, tableName);
    if( !tableName.length() ) return;
    GString path, file, fullPath;
    fullPath = fileNameDropZone->text();
    file = fullPath;

    #ifdef MAKE_VC
    fullPath = fullPath.translate('/', '\\');
    path = path.translate('/', '\\');
    file = file.translate('/', '\\');
    if( fullPath.occurrencesOf('\\') > 0 ) path = fullPath.subString(1,fullPath.lastIndexOf('\\'));
    else path = "";
    #else
    if( fullPath.occurrencesOf('/') > 0 ) path = fullPath.subString(1,fullPath.lastIndexOf('/'));
    else path = "";
    #endif

    *m_gstrPrevDir = path;

    if( !GFile::fileExists(file) )
    {
        writeLog("Cannot open "+file+". If the file exists, maybe try running PMF as Admin or root?");
        return;
    }
	deb("startPGSQLImport", "open file ...");
    GFile f(file);
	deb("startPGSQLImport", "open file ok");
    GString line;
	deb("startPGSQLImport", "read options ...");
    GString delim = m_pExpImpOptions->getFieldValue(ExpImpOptions::TYP_CSV, "Delimiter");
    int commitCount = m_pExpImpOptions->getFieldValue(ExpImpOptions::TYP_CSV, "CommitCount").asInt();
    int byteaAsFile = m_pExpImpOptions->getCheckBoxValue(ExpImpOptions::TYP_CSV, "ByteaFiles");
    int xmlAsFile = m_pExpImpOptions->getCheckBoxValue(ExpImpOptions::TYP_CSV, "XmlFiles");
    int textAsFile = m_pExpImpOptions->getCheckBoxValue(ExpImpOptions::TYP_CSV, "TextFiles");
    int header = m_pExpImpOptions->getCheckBoxValue(ExpImpOptions::TYP_CSV, "Header");
	deb("startPGSQLImport", "read options ok");
    if( !delim.strip().length() ) delim ="|";
    if( f.lines() == 0 ) return;
    remove(m_strLogFile);
    if( f.lines() == 0 )
    {
        writeLog("No lines to import in file "+file);
        return;
    }

    GString err;
	deb("startPGSQLImport", "start read...");
    line = f.initLineCrs();
    if( header )
    {
        if( f.lines() == 1 )
        {
            writeLog("No lines to import in file "+file);
            return;
        }
        f.nextLineCrs();
    }
    if( runCsvChecks(&pmfTable, line, delim) == 2 )f.nextLineCrs();
    if( runCsvChecks(&pmfTable, line, delim) == 1 )
    {
        writeLog("First line: Cannot import: Number of columns in file do not match columns");
        return;
    }
    if( commitCount > 0 ) err = m_pDSQL->initAll("BEGIN");
    IMPORT_PARAMS params;
    params.fileIn = file;
    params.pmfTable = &pmfTable;
    params.byteaAsFile = byteaAsFile;
    params.commitCount = commitCount;
    params.delim = delim;
    params.xmlAsFile = xmlAsFile;
    params.textAsFile = textAsFile;
    params.header = header;
    aThread->setArgs(&params);


    aThread->start();
    deb("callImport", "Starting thread...done");
    GStuff::dormez(300);
    deb("callImport", "calling exec");
    tb->exec();
    deb("callImport", "exec done");
}

void ImportBox::startDB2CsvImport()
{
    GString tableName = getTargetTable();
    //tableName = GStuff::decorateTabName(tableNameLE->text());

    PmfTable pmfTable =  PmfTable(m_pDSQL, tableName);
    if( !tableName.length() ) return;
    GString path, file, fullPath;
    fullPath = fileNameDropZone->text();
    file = fullPath;

    #ifdef MAKE_VC
    fullPath = fullPath.translate('/', '\\');
    path = path.translate('/', '\\');
    file = file.translate('/', '\\');
    if( fullPath.occurrencesOf('\\') > 0 ) path = fullPath.subString(1,fullPath.lastIndexOf('\\'));
    else path = "";
    #else
    if( fullPath.occurrencesOf('/') > 0 ) path = fullPath.subString(1,fullPath.lastIndexOf('/'));
    else path = "";
    #endif

    *m_gstrPrevDir = path;

    GFile f(file);
    GString line;
    GString delim = m_pExpImpOptions->getFieldValue(ExpImpOptions::TYP_CSV, "Delimiter");
    int commitCount = m_pExpImpOptions->getFieldValue(ExpImpOptions::TYP_CSV, "CommitCount").asInt();
    int byteaAsFile = m_pExpImpOptions->getCheckBoxValue(ExpImpOptions::TYP_CSV, "ByteaFiles");
    int xmlAsFile = m_pExpImpOptions->getCheckBoxValue(ExpImpOptions::TYP_CSV, "XmlFiles");
    int header = m_pExpImpOptions->getCheckBoxValue(ExpImpOptions::TYP_CSV, "Header");

    if( !delim.strip().length() ) delim ="|";
    if( f.lines() == 0 ) return;
    remove(m_strLogFile);
    if( f.lines() == 0 )
    {
        writeLog("No lines to import in file "+file);
        return;
    }

    GString cmd, err;
    line = f.initLineCrs();
    int count = 0;
    int fullCount = 0;
    if( header )
    {
        if( f.lines() == 1 )
        {
            writeLog("No lines to import in file "+file);
            return;
        }
        f.nextLineCrs();
    }
    if( runCsvChecks(&pmfTable, line, delim) == 2 )f.nextLineCrs();
    if( runCsvChecks(&pmfTable, line, delim) == 1 )
    {
        writeLog("Cannot import: Number of columns in file do not match columns");
        return;
    }
    while( 1 )
    {
        if( !aThread->isAlive() )
        {
            if( tb ) tb->close();
            break;
        }
        line = f.lineAtCrs().stripTrailing('\n');
        fullCount++;
        cmd = createDb2CsvInsertCmd(&pmfTable, line, delim, byteaAsFile, xmlAsFile);
        if( cmd == ERR_COL_NUMBER )
        {
            writeLog("Line #"+GString(fullCount)+" cannot be imported: Wrong number of columns");
            if( !f.nextLineCrs() ) break;
            continue;
        }
        if( err.length() ) writeLog("Line #"+GString(fullCount)+" cannot be imported: "+err);
        count++;

        if( count >= commitCount && commitCount > 0 )
        {
            count = 0;
            m_pDSQL->commit();
        }
        if( !f.nextLineCrs() ) break;
    }
}
/*
void ImportBox::runSqlInserts(IMPORT_TYPE type)
{
    IMPORT_PARAMS * pParams = aThread->getParams();
    //GFile *fIn = , PmfTable* pmfTable, int commitCount,  GString delim, int byteaAsFile, int xmlAsFile, int header

    GFile fIn(pParams->fileIn);
    GString line, err, cmd;
    int count = 0;
    int commitCount = 0;
    int fullCount = 0;
    line = fIn.initLineCrs();
    if( pParams->header )
    {
        if( fIn.lines() == 1 )
        {
            writeLog("No lines to import in file "+pParams->fileIn);
            return;
        }
        fIn.nextLineCrs();
    }
    //pass struct?
    if( runCsvChecks(pParams->pmfTable, line, pParams->delim) == 2 )fIn.nextLineCrs();
    if( runCsvChecks(pParams->pmfTable, line, pParams->delim) == 1 )
    {
        writeLog("Cannot import: Number of columns in file do not match columns");
        return;
    }
    while( 1 )
    {
        if( !aThread->isAlive() ) break;
        line = fIn.lineAtCrs().stripTrailing('\n');
        fullCount++;
        //pass struct?
        if( m_pDSQL->getDBType() == DB2 && csvRB->isChecked() )cmd = createDb2CsvInsertCmd(pParams->pmfTable, line, pParams->delim, pParams->byteaAsFile, pParams->xmlAsFile);
        else if( m_pDSQL->getDBType() == POSTGRES ) cmd = createPgsqlCsvInsertCmd(pParams->pmfTable, line, pParams->delim, pParams->byteaAsFile, pParams->xmlAsFile, pParams->textAsFile, "");
        else return;
        if( cmd == ERR_COL_NUMBER )
        {
            writeLog("Line #"+GString(fullCount)+" cannot be imported: Wrong number of columns");
            if( !fIn.nextLineCrs() ) break;
            continue;
        }
        err = m_pDSQL->initAll(cmd);
        if( err.length() ) writeLog("Line #"+GString(fullCount)+" cannot be imported: "+err);
        count++;

        if( count >= commitCount && commitCount > 0 )
        {
            count = 0;
            m_pDSQL->commit();
        }
        if( !fIn.nextLineCrs() ) break;
    }
}
*/

GString ImportBox::createDb2CsvInsertCmd(PmfTable * pmfTable, GString line, GString delim, int byteaAsFile, int xmlAsFile)
{
    GString data;
    GSeq <GString> lobFileSeq;
    GSeq <long> lobTypeSeq;

    GString cmd = "INSERT INTO "+pmfTable->quotedName()+" (";
    for( int i = 1; i<= pmfTable->columnCount(); ++i )
    {
        GString colName = pmfTable->column(i)->quotedName();
        if( pmfTable->column(i)->identity().length()  ) continue;
        cmd += colName + GString(",");
    }
    cmd = cmd.stripTrailing(",") + ") VALUES (";
    GSeq <GString> elmts = line.split(delim);

    if( pmfTable->columnCount() != (int)elmts.numberOfElements()) return ERR_COL_NUMBER;

    for(int i = 1; i <= (int)elmts.numberOfElements(); ++i )
    {
        if( pmfTable->column(i)->identity().length()  ) continue;
        PmfColumn *pCol = pmfTable->column(i);
        GString x = elmts.elementAtPosition(i);
        if( elmts.elementAtPosition(i) != "NULL" && pCol->colTypeName() == "BLOB" && byteaAsFile )
        {
            cmd += GString("?,");
            lobFileSeq.add(elmts.elementAtPosition(i));
            lobTypeSeq.add(404);
        }
        else if( elmts.elementAtPosition(i) != "NULL" && pCol->colTypeName() == "XML" && xmlAsFile)
        {
            cmd += GString("?,");
            lobFileSeq.add(elmts.elementAtPosition(i));
            lobTypeSeq.add(988);
        }
        else cmd += elmts.elementAtPosition(i) + GString(",");
    }
    cmd = cmd.stripTrailing(",") + ")";
    int erc = m_pDSQL->uploadBlob(cmd, &lobFileSeq, &lobTypeSeq);
    printf("CMD: %s\n", (char*) cmd);
    if( erc ) return m_pDSQL->sqlError();
    return "";

}

int ImportBox::runCsvChecks(PmfTable * pmfTable, GString line, GString delim)
{
    line = line.strip('\n');
    GSeq <GString> elmts = line.split(delim);
    if( (int)elmts.numberOfElements() != pmfTable->columnCount() )
    {
        writeLog("-- No match: Number of cols in file: "+GString(elmts.numberOfElements())+", cols in table: "+GString(pmfTable->columnCount()));
        return 1;
    }
    GString elmString, colString;
    for( int i = 1; i<= pmfTable->columnCount(); ++i )
    {
        elmString += elmts.elementAtPosition(i).upperCase();
        colString += GString(pmfTable->column(i)->colName()).upperCase();
    }
    if( elmString == colString ) return 2;
    return 0;
}


GString ImportBox::createPgsqlCsvInsertCmd(GString path, PmfTable * pmfTable, GString line, GString delim, int byteaAsFile, int xmlAsFile, int textAsFile)
{
    GString data;
    GString cmd = "INSERT INTO "+pmfTable->quotedName()+" (";
    for( int i = 1; i<= pmfTable->columnCount(); ++i )
    {
        GString colName = pmfTable->column(i)->quotedName();
        if( pmfTable->column(i)->identity().length()  ) continue;
        cmd += colName + GString(",");
    }
    cmd = cmd.stripTrailing(",") + ") VALUES (";
    GSeq <GString> elmts = line.split(delim);

    if( pmfTable->columnCount() != (int)elmts.numberOfElements()) return ERR_COL_NUMBER;

    for(int i = 1; i <= (int)elmts.numberOfElements(); ++i )
    {
        if( pmfTable->column(i)->identity().length()  ) continue;
        PmfColumn *pCol = pmfTable->column(i);
        if( elmts.elementAtPosition(i) != "NULL" &&
               (  (pCol->colTypeName() == "bytea"  && byteaAsFile) ||
                  (pCol->colTypeName() == "text"  && byteaAsFile) ||
                  (pCol->colTypeName() == "text"  && textAsFile) ||
                  (pCol->colTypeName() == "xml"  && xmlAsFile) ) )
        {
            loadFileIntoBuf(elmts.elementAtPosition(i), path, &data);
            GStuff::convToSQL(data);
            cmd += data + GString(",");
        }
        else
        {
            GString tmp = elmts.elementAtPosition(i).fromUtf8();
            GStuff::convToSQL(tmp);
            cmd += tmp + GString(",");
        }
    }
    cmd = cmd.stripTrailing(",") + ")";
    return cmd;
}

GString ImportBox::readFromCompressedSource(GString inputFile)
{

    GString tableName = getTargetTable();
    //tableName = GStuff::decorateTabName(tableNameLE->text());
    PmfTable pmfTable =  PmfTable(m_pDSQL, tableName);
    if( !tableName.length() ) return "";


    int commitCount = 1000; //m_pExpImpOptions->getFieldValue(ExpImpOptions::TYP_CSV, "CommitCount").asInt();

    QProgressDialog qpd("Importing rows...", "Cancel", 0, 1, this);
    qpd.setWindowModality(Qt::WindowModal);
    qpd.setMinimumDuration(1);
    qpd.show();
    qpd.setValue(1);

    GString cmd, err;
    qpd.setWindowTitle("Uncompressing...");
    qpd.setMinimumWidth(400);

    // 1. Open and read the compressed archive file
    QFile archiveFile(inputFile);
    if (!archiveFile.open(QIODevice::ReadOnly))
    {
        qpd.close();
        writeLog("Could not open "+inputFile+" for reading");
        return "Could not open "+inputFile+" for reading";
    }
    QByteArray compressedData = archiveFile.readAll();
    archiveFile.close();

    // 2. Decompress the data using qUncompress
    QByteArray decompressedData = qUncompress(compressedData);
    if (decompressedData.isEmpty())
    {
        qpd.close();
        writeLog("Could not uncompress "+inputFile);
        return "Decompression failed or archive data is empty.";
    }

    // 4. Stream out the structured file payloads
    int rowCount = 0;
    printf("Start count\n");
    QString fileName;
    QByteArray fileData;

    QDataStream in(&decompressedData, QIODevice::ReadOnly);
    while (!in.atEnd())
    {
        in >> fileName;
        in >> fileData;
        rowCount++;
    }
    if( rowCount > 1 ) rowCount--; //First entry in file is list of compressed files
    printf("rowcount: %i\n", rowCount);
    qpd.setRange(0, rowCount);
    qpd.setWindowTitle("Importing...");
    qpd.repaint();

    //Reset to start
    in.device()->seek(0);
    //in.setVersion(QDataStream::Qt_6_0); // Must match the version used to compress

    int fullCount = 0;
    int count = 0;
    while (!in.atEnd())
    {
printf("in while....\n");
        // Extract the file metadata and data payload sequentially
        in >> fileName;
        in >> fileData;
        GString fName = QString(fileName);
        GString fData = QString(fileData);
        if( !fullCount )
        {
            fullCount++;
            continue;
        }

        QFile outFile("/home/moi/develop/c/pmf6/debug.txt");
        outFile.open(QIODevice::WriteOnly);
        outFile.write(fileData);
        outFile.close();

        cmd = createPgsqlOwnInsertCmd(&pmfTable, fData);
        printf("CMD: %s\n", (char*) cmd);


        if( cmd == ERR_COL_NUMBER )
        {
            writeLog("Record #"+GString(fullCount)+" cannot be imported: Wrong number of columns");
            m_sqlErc = 1;
            continue;
        }
        err = "";
        err = m_pDSQL->initAll(cmd);
        if( err.length() )
        {
            writeLog("Record #"+GString(fullCount)+" cannot be imported: "+err);
            m_pDSQL->initAll("ROLLBACK");
            m_pDSQL->initAll("BEGIN");
            m_sqlErc = 1;
        }

        fullCount++;
        count++;
        printf("count: %i, full: %i\n", count, fullCount);
        if( count >= commitCount && commitCount > 0 )
        {
            err = m_pDSQL->initAll("COMMIT");
            m_pDSQL->initAll("BEGIN");
            if( m_pDSQL->sqlCode() ) writeLog("Committed "+GString(count)+" transactions, error: "+err);
            else writeLog("Committed "+GString(count)+" transactions");
            count = 0;
        }

        if( fullCount < 100 || !(fullCount % 10) )
        {
            qpd.setLabelText("Processed "+GString(fullCount)+" of "+GString(rowCount)+" records");
            qpd.setValue(fullCount);
        }
        qpd.repaint();
        if( qpd.wasCanceled() )
        {
            break;
        }
    }
    qpd.close();
    if( fullCount > 1 ) fullCount--; //First entry in source is file containing filenames
    writeLog("Processed "+GString(fullCount)+" of "+GString(rowCount)+" records");
    displayLog();

    return "";
}






GString ImportBox::createPgsqlOwnInsertCmd(PmfTable * pmfTable, GString data )
{       
    GSeq <GString> elmts;
    GString cmd = "INSERT INTO "+pmfTable->quotedName()+" (";
    for( int i = 1; i<= pmfTable->columnCount(); ++i )
    {        
        GString colName = pmfTable->column(i)->quotedName();
        if( pmfTable->column(i)->identity().length()  ) continue;
        cmd += colName + GString(",");
    }
    cmd = cmd.stripTrailing(",") + ") VALUES (";    
    elmts = data.split(DEF_DELIM);
    if( pmfTable->columnCount() != (int)elmts.numberOfElements()) return ERR_COL_NUMBER;
    for(int i = 1; i <= (int)elmts.numberOfElements(); ++i )
    {
        if( pmfTable->column(i)->identity().length()  ) continue;
        GString tmp = elmts.elementAtPosition(i);
        tmp = GStuff::decryptFromBase64(tmp);
        GStuff::convToSQL(tmp);
        cmd += tmp + GString(",");
    }
    cmd = cmd.stripTrailing(",") + ")";
    printf("CMD: %s\n", (char*) cmd);
    return cmd;

/*
    if( pmfTable->columnCount() != elmts.numberOfElements()) return ERR_COL_NUMBER;

    for(int i = 1; i <= elmts.numberOfElements(); ++i )
    {
        if( pmfTable->column(i)->identity().length()  ) continue;
        GString tmp = elmts.elementAtPosition(i);
        tmp = GStuff::decryptFromBase64(tmp);
        GStuff::convToSQL(tmp);
        cmd += tmp + GString(",");
    }
    cmd = cmd.stripTrailing(",") + ")";
    return cmd;
*/

    /*
    //if( type == IMP_FILE_PSQL_OWN )
    for(int i = 1; i <= elmts.numberOfElements(); ++i )
    {

        if( pmfTable->column(i)->identity().length()  ) continue;
        PmfColumn *pCol = pmfTable->column(i);
        if( elmts.elementAtPosition(i) != "NULL" &&
               (  (pCol->colTypeName() == "bytea"  && byteaAsFile) ||
                  (pCol->colTypeName() == "text"  && byteaAsFile) ||
                  (pCol->colTypeName() == "text"  && textAsFile) ||
                  (pCol->colTypeName() == "xml"  && xmlAsFile) ) )
        {
            loadFileIntoBuf(elmts.elementAtPosition(i), path, &data);
            GStuff::convToSQL(data);
            cmd += data + GString(",");
        }
        else
        {
            GString tmp = elmts.elementAtPosition(i).fromUtf8();
            GStuff::convToSQL(tmp);
            cmd += tmp + GString(",");
        }
    }
    cmd = cmd.stripTrailing(",") + ")";
    return cmd;
    */

}


int ImportBox::loadFileIntoBuf(GString fileName, GString path, GString* data)
{

    if( fileName.occurrencesOf("\\") ) fileName = fileName.subString(fileName.lastIndexOf("\\")+1, fileName.length()).strip();
    else if( fileName.occurrencesOf("/") )  fileName = fileName.subString(fileName.lastIndexOf("/")+1, fileName.length()).strip();
#ifdef MAKE_VC
    fileName = path+"\\"+fileName;
#else
        fileName = path+"/"+fileName;
#endif

    FILE * f;
    f = GFile::gFopen(fileName, "rb");
    if( f != NULL )
    {
        char* fb;
        int sz;
        fseek(f, 0, SEEK_END);
        sz = ftell(f);
        fseek(f, 0, SEEK_SET);

        fb = new char[sz+1];
        fread(fb, 1, sz, f);
        fclose(f);
        fb[sz] = '\0';
        *data = GString(fb, sz).stripTrailing('\n');        
        delete[] fb;
        return 0;
    }
    return 1;
}

int ImportBox::loadFileIntoBuf(GString fileName, char* fileBuf, int *size)
{
    FILE * f;
    f = GFile::gFopen(fileName, "rb");
    if( f != NULL )
    {
        char* fb;
        int sz;
        fseek(f, 0, SEEK_END);
        sz = ftell(f);
        fseek(f, 0, SEEK_SET);

        fb = new char[sz+1];
        fread(fb, 1, sz, f);
        fclose(f);
        fb[sz] = '\0';
        *size = sz;
        fileBuf = fb;
        return 0;
    }
    return 1;
}


void ImportBox::writeLog(GString msg)
{
    GFile logFile(m_strLogFile);
    logFile.addLine(msg);
}

void ImportBox::startDB2Import()
{

    GString format;
    GString action, modifier, copyTarget;

    if( m_pExpImpOptions != NULL)
    {
        if( importRB->isChecked() )  modifier = m_pExpImpOptions->createModifiedString(ExpImpOptions::TYP_ALL);
        else if( loadRB->isChecked() )  modifier = m_pExpImpOptions->createModifiedString(ExpImpOptions::TYP_LOAD);
        if( m_pExpImpOptions->getCheckBoxValue(ExpImpOptions::TYP_LOAD, "copy yes") )
        {
            copyTarget = m_pExpImpOptions->getFieldValue(ExpImpOptions::TYP_LOAD, "to ");
        }
    }

    if( delRB->isChecked() )
    {
        if( m_pExpImpOptions != NULL) modifier += " "+ m_pExpImpOptions->createModifiedString(ExpImpOptions::TYP_DEL);
        format = "DEL" ;
    }
    else if( ixfRB->isChecked() )
    {
        if( m_pExpImpOptions != NULL) modifier += " "+ m_pExpImpOptions->createModifiedString(ExpImpOptions::TYP_IXF);
        format = "IXF";
    }
    if(wsfRB->isChecked() ) format = "WSF";

    if( insRB->isChecked() ) action = "INSERT INTO ";
    if( updRB->isChecked() ) action = "INSERT_UPDATE INTO ";
    if( crtRB->isChecked() ) action = "CREATE INTO ";
    if( replRB->isChecked() ) action = "REPLACE INTO ";
    if( repCrRB->isChecked() ) action = "REPLACE_CREATE INTO ";

    //Some of these checks were done above, but this runs in a thread.
    GString tableName = getTargetTable();

    //Create table: tableName from LineEdit
    if( crtRB->isChecked() || repCrRB->isChecked() )
    {
        tableName = GStuff::decorateTabName(tableNameLE->text());
    }

    if( !tableName.length() ) return;
    action += tableName;

    GString path, file, fullPath;
    fullPath = fileNameDropZone->text();
    file = fullPath;

    #ifdef MAKE_VC
    fullPath = fullPath.translate('/', '\\');
    path = path.translate('/', '\\');
    file = file.translate('/', '\\');
    if( fullPath.occurrencesOf('\\') > 0 ) path = fullPath.subString(1,fullPath.lastIndexOf('\\'));
    else path = "";
    #else
    if( fullPath.occurrencesOf('/') > 0 ) path = fullPath.subString(1,fullPath.lastIndexOf('/'));
    else path = "";
    #endif

    *m_gstrPrevDir = path;
    //On error: Try again w/out "lobsinfile


    DBAPIPlugin * pAPI = new DBAPIPlugin(m_pDSQL->getDBTypeName());
    m_importMsg = "";
    if( !pAPI )
    {
        m_importMsg += "Could not load DBAPiPlugin (should be in the 'plugin' subdirectory)\n";
        return;
    }
    pAPI->setGDebug(m_pGDeb);
    m_sqlErc = 0;
    m_sqlErrTxt = "";

    //Last param is modifier
    //0: None
    //1: MODIFIED BY LOBSINFILE
    //2: MODIFIED BY IDENTITYIGNORE
    //3: MODIFIED BY IDENTITYIGNORE AND LOBSINFILE
    //4: MODIFIED BY IDENTITYOVERRIDE
    GSeq<GString> pathSeq;

    pathSeq.add(path.strip());
    if( loadRB->isChecked() )
    {
        m_importMsg += "----------\n";
        m_importMsg += " Modifier: "+modifier+"\n";
        m_importMsg += " CopyTarget: "+copyTarget+"\n";
        m_importMsg += "----------\n";
        m_sqlErc = pAPI->loadFromFileNew(file, &pathSeq, format, action, m_strLogFile, modifier, copyTarget);
        if( m_sqlErc) m_sqlErrTxt = pAPI->SQLError();

        if( m_sqlErc && m_sqlErc != 3107) m_sqlErc = pAPI->loadFromFileNew(file, &pathSeq, format, action, m_strLogFile, "lobsinfile identityignore", copyTarget);
        if( m_sqlErc && m_sqlErc != 3107) m_sqlErc = pAPI->loadFromFileNew(file, &pathSeq, format, action, m_strLogFile, "identityignore", copyTarget);
        if( m_sqlErc && m_sqlErc != 3107) m_sqlErc = pAPI->loadFromFileNew(file, &pathSeq, format, action, m_strLogFile, "lobsinfile", copyTarget);
        if( m_sqlErc && m_sqlErc != 3107) m_sqlErc = pAPI->loadFromFileNew(file, &pathSeq, format, action, m_strLogFile, "FORCECREATE", copyTarget);
        if( !m_sqlErc )
        {
            m_importMsg += "--- LOAD RETURNED NO ERROR.\n";
        }

    }
    else
    {
//        m_sqlErc = pAPI->importTable(file, &pathSeq, format, action, m_strLogFile, modifier);
//        if( m_sqlErc && m_sqlErc != 3107 ) m_sqlErc = pAPI->importTable(file, &pathSeq, format, action, m_strLogFile, modifier);
//        if( m_sqlErc && m_sqlErc != 3107 ) m_sqlErc = pAPI->importTable(file, &pathSeq, format, action, m_strLogFile, modifier);
//        if( m_sqlErc && m_sqlErc != 3107 )
//        {
//            m_sqlErrTxt = pAPI->SQLError();
//            errorLB->addItem("Trying again without LOBs and FORCECREATE...");
//            m_sqlErc = pAPI->importTable(file, &pathSeq, format, action, m_strLogFile, modifier);
//        }
        remove(m_strLogFile);
        m_sqlErc = pAPI->importTableNew(file, &pathSeq, format, action, m_strLogFile, "lobsinfile identityignore "+modifier);
        if( m_sqlErc && m_sqlErc != 3107 && m_sqlErc != -3005) m_sqlErc = pAPI->importTableNew(file, &pathSeq, format, action, m_strLogFile, "identityignore "+modifier);
        if( m_sqlErc && m_sqlErc != 3107 && m_sqlErc != -3005) m_sqlErc = pAPI->importTableNew(file, &pathSeq, format, action, m_strLogFile, "lobsinfile "+modifier);
        if( m_sqlErc && m_sqlErc != 3107 && m_sqlErc != -3005)
        {
            m_sqlErrTxt = pAPI->SQLError();
            m_importMsg += "Trying again without LOBs and FORCECREATE...\n";
            m_sqlErc = pAPI->importTableNew(file, &pathSeq, format, action, m_strLogFile, "FORCECREATE "+modifier);
        }
    }
    delete pAPI;

}

void ImportBox::runLoadChecks()
{
    PmfTable pmfTable(m_pDSQL, currentTable);
    GString property, outMsg, cmd;
    GString schema = pmfTable.tabSchema();
    GString table  = pmfTable.tabName();
    m_pDSQL->initAll("select STATUS, ACCESS_MODE, PROPERTY from SYSCAT.TABLES WHERE TabSchema='"+schema+"' and TabName='"+table+"'");
    if( m_pDSQL->numberOfRows() == 1 )
    {
        if( m_pDSQL->rowElement(1, "STATUS").strip().upperCase() != "'N'" ||  m_pDSQL->rowElement(1, "ACCESS_MODE").strip().upperCase() != "'F'")
        {
            outMsg = "Table is in integrity pending state.\n";
            outMsg += "Would you like to run\nSET INTEGRITY FOR <table> IMMEDIATE CHECKED?";
            cmd = "SET INTEGRITY FOR "+currentTable+" IMMEDIATE CHECKED";
            property = m_pDSQL->rowElement(1, "PROPERTY").strip().strip("'").upperCase();
            if(property.length() > 0)
            {
                if( property[1] == 'Y')
                {
                    outMsg = "This appears to be a user maintained materialized query table.\n";
                    outMsg += "Would you like to run\nSET INTEGRITY FOR <table> ALL IMMEDIATE UNCHECKED?";
                    cmd = "SET INTEGRITY FOR "+currentTable+" ALL IMMEDIATE UNCHECKED";
                }
            }
            if( QMessageBox::question(this, "PMF", outMsg, QMessageBox::Yes, QMessageBox::No) != QMessageBox::Yes ) return;
            GString err = m_pDSQL->initAll(cmd);
            if( err.length() )m_importMsg += "!!! INTEGRITY CHECK failed: "+err+"\n";
            else m_importMsg += "--- INTEGRITY CHECK returned no error.\n";
        }
    }
    for( int i = 1; i <= pmfTable.columnCount(); ++i )
    {
        int max = 0;
        if( GString(pmfTable.column(i)->misc()).occurrencesOf("GENERATED ALWAYS") )
        {
            cmd = "select max(" +pmfTable.column(i)->colName()+") from "+currentTable;
            GString err = m_pDSQL->initAll(cmd);
            if( !err.length() )
            {
                max = m_pDSQL->rowElement(1, 1).strip("'").asInt()+1;
                outMsg = "Column "+pmfTable.column(i)->colName()+" is GENERATED ALWAYS. Do you want to restart the counter with current MAX?";
                if( QMessageBox::question(this, "PMF", outMsg, QMessageBox::Yes, QMessageBox::No) == QMessageBox::Yes )
                {
                    cmd = "ALTER TABLE "+currentTable+" ALTER COLUMN " +pmfTable.column(i)->colName()+" RESTART WITH "+GString(max);
                    err = m_pDSQL->initAll(cmd);
                    if(err.length())msg(err);
                }
            }
        }
    }
}


void ImportBox::CancelClicked()
{
    fileNameDropZone->clearFileList();
    remove(m_strLogFile);
    close();
}

void ImportBox::getFileClicked()
{
    QStringList filenames = QFileDialog::getOpenFileNames(this, "Select file to import", *m_gstrPrevDir);

    if( filenames.isEmpty() ) return;
    else if (filenames.count() == 1 ) fileNameDropZone->setText(filenames.at(0));
    else fileNameDropZone->setText("["+GString(filenames.count()+" files]"));
    m_impFileSeq.removeAll();
    for( int i = 0; i < filenames.count(); ++i )
    {
        m_impFileSeq.add(GString(filenames.at(i)));
    }
    GString ret = setFilesToImport(m_impFileSeq);
    if( ret != "OK" )
    {
        fileNameDropZone->clearFileList();
        if(ret.length()) msg(ret);
    }
}

short ImportBox::fillLB(GSeq <GString> * tableNameSeq)
{

    for( unsigned i=1; i<=tableNameSeq->numberOfElements(); ++i)
    {
        tableLB->addItem(tableNameSeq->elementAtPosition(i));
    }
    return 0;
}

void ImportBox::deleteErrLog()
{
    errorLB->clear();
    remove(m_strLogFile);
//    QFile f(m_strLogFile);
//    f.remove();

    //if( !f.remove() ) errorLB->addItem("<Could Not Remove File "+m_strLogFile+". Sorry.>");

}
void ImportBox::setSchema(GString schema)
{
    iSchema = schema;
}
void ImportBox::fillLB(GString schema, GString table)
{
    GString name;
    m_pDSQL->getTables(schema);
    tableLB->clear();
    QListWidgetItem *pItem = NULL;
    int pos = -1;
    for( unsigned int i=1; i<=m_pDSQL->numberOfRows(); ++i)
    {
        name   = m_pDSQL->rowElement(i,1).strip().strip("'").strip();
        new QListWidgetItem(name, tableLB);
        if( "\""+schema+"\".\""+name+"\"" == table )
        {
            pos = i-1;
            pItem = tableLB->item(pos);
            pItem->setSelected(true);
            tableLB->setCurrentRow(pos);
        }
    }
}
void ImportBox::schemaSelected(int index)
{
    fillLB(schemaCB->itemText(index));
    currentSchema = schemaCB->itemText(index);
}

void ImportBox::setButtons()
{
    csvRB->hide();
    psqlRB->hide();
    ixfRB->hide();
    delRB->hide();
    wsfRB->hide();
    csvRB->hide();
    psqlRB->hide();

    csvRB->setDisabled(true);
    psqlRB->setDisabled(true);
    ixfRB->setDisabled(true);
    delRB->setDisabled(true);
    wsfRB->setDisabled(true);
    wsfRB->setDisabled(true);
    delRB->setDisabled(true);

    insRB->setDisabled(true);
    crtRB->setDisabled(true);
    updRB->setDisabled(true);
    replRB->setDisabled(true);
    repCrRB->setDisabled(true);


    loadRB->setDisabled(true);

    if( m_pDSQL->getDBType() == POSTGRES )
    {
        psqlRB->show();
        csvRB->show();

        psqlRB->setEnabled(true);
        csvRB->setEnabled(true);

    }

    if(m_pDSQL->getDBType() == DB2 || m_pDSQL->getDBType() == DB2ODBC )
    {
        delRB->show();
        wsfRB->show();
        ixfRB->show();

        delRB->setEnabled(true);
        wsfRB->setEnabled(true);
        ixfRB->setEnabled(true);
        loadRB->setDisabled(false);
        insRB->setDisabled(false);
        crtRB->setDisabled(false);
        updRB->setDisabled(false);
        replRB->setDisabled(false);
        repCrRB->setDisabled(false);

    }
    if( m_pDSQL->getDBType() == MARIADB )
    {
        ixfRB->show();
        ixfRB->setEnabled(true);
        ixfRB->setText("Standard");
    }

}


IMPORT_TYPE ImportBox::importTypeFromFile(GString file)
{
    setButtons();
    FILE *f;
    char *buffer;
    unsigned long size;
    IMPORT_TYPE type = IMP_FILE_UNKNOWN;

    f = GFile::gFopen(file, "rb");
    if( !f ) return type;

    //Get file size
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    fseek(f, 0, SEEK_SET);
    //Read max 1000 bytes from file
    if( size > 1000 ) size = 1000;
    buffer=(char *)malloc(size+1);
    fread(buffer, size, sizeof(char), f);


    if( GString(buffer, 20).occurrencesOf("IXF")) type = IMP_FILE_IXF;
    else if(GString(buffer, 20).occurrencesOf("PMF_BASE64_Export") ) type = IMP_FILE_PSQL_OWN;
    else if( GString(buffer, 8, GString::HEX) == GString("0000020004040700") ) type = IMP_FILE_WSF;
    else if ( memchr(buffer, '\0', size) == NULL ) type = IMP_FILE_DEL;
    else if ( !GString(buffer, 20).isSomewhatPrintable() ) type = IMP_FILE_PSQL_ZIP;
    fclose(f);
    free(buffer);
    return type;
}

void ImportBox::setImportTypeFromFileType(GString file)
{
    setButtons();
    QFont font = this->font();
    font.setBold(true);

    if(m_pDSQL->getDBType() == POSTGRES)
    {
        if( importTypeFromFile(file) == IMP_FILE_PSQL_OWN || importTypeFromFile(file) == IMP_FILE_PSQL_ZIP)
        {
            psqlRB->setChecked(true);
            psqlRB->setText("Compressed Data (guessed)");
        }
        else
        {
            csvRB->setChecked(true);
            csvRB->setText("CSV Format (guessed)");
        }
    }
    else if( importTypeFromFile(file) == IMP_FILE_IXF )
    {
        ixfRB->setChecked(true);
        ixfRB->setText("IXF Format (guessed)");
        ixfRB->setFont(font);
    }
    else if( importTypeFromFile(file) == IMP_FILE_WSF )
    {
        wsfRB->setChecked(true);
        wsfRB->setText("WSF Format (guessed)");
        wsfRB->setFont(font);
    }
    else if ( importTypeFromFile(file) == IMP_FILE_DEL )
    {
        delRB->setChecked(true);
        delRB->setText("DEL Format (guessed)");
        delRB->setFont(font);
    }
}



int ImportBox::checkForSameImportType(GSeq<GString> *fileSeq)
{
    if( fileSeq->numberOfElements() > 1 )
    {
        IMPORT_TYPE type = importTypeFromFile(fileSeq->elementAtPosition(1));
        for( int i = 2; i <= (int)fileSeq->numberOfElements(); ++i )
        {
            if( importTypeFromFile(fileSeq->elementAtPosition(1)) != type )
            {
                return 1;
            }
        }
    }
    return 0;
}

int ImportBox::showMultiImport(GSeq<GString> *fileSeq)
{
    if( fileSeq->numberOfElements() <= 1 ) return QDialog::Accepted;
    MultiImport * foo = new MultiImport(m_pGDeb, m_pDSQL, this);
    GString fileName;
    for( int i = 1; i <= (int)fileSeq->numberOfElements(); ++i )
    {
        fileName = Helper::fileNameFromPath(fileSeq->elementAtPosition(i));
        foo->createRow(fileName, schemaFromFile(fileName), tableFromFile(fileName));
    }    
    return foo->exec();
}

GString ImportBox::setFilesToImport(GSeq<GString> fileSeq)
{
    m_impFileSeq.removeAll();
    if( fileSeq.numberOfElements() == 0 )
    {
        handleImportFiles();
        return "OK";
    }
    if( checkForSameImportType(&fileSeq) )
    {
        fileNameDropZone->clearFileList();
        return "Files are not of same type (IXF, DEL, WSF)";
    }
    for( int i = 2; i <= (int)fileSeq.numberOfElements(); ++i )
    {
        if( !canMapToTable(fileSeq.elementAtPosition(i)) )
        {
            fileNameDropZone->clearFileList();
            GString m = "Not all files can be mapped to tables. The filenames must be in the form of\n\n";
            m += "[Schema].[Table] or\n[Schema].[Table].[Extension]\n\n";
            m += "PMF will then import the files into the corresponding tables.";
            m += "\n\nHint: When importing LOBs, do *not* select the files containing the actual LOBs.";
            return m;
        }
    }

    m_impFileSeq = fileSeq;
    handleImportFiles();
    int rc = showMultiImport(&fileSeq);
    if( rc != QDialog::Accepted )
    {
        m_impFileSeq.removeAll();
        setImportOptionsEnabled(true);
        return "";
    }
    return "OK";

    //Todo:
    //Check types
    //guessSchemaAndTableFromFile
    //Create struct
//    fileNameLE->setText(file);
//    setImportTypeFromFileType();
//    guessSchemaAndTableFromFile();
}

void ImportBox::setImportOptionsEnabled(bool enabled)
{
    crtRB->setEnabled(enabled);
    repCrRB->setEnabled(enabled);
    schemaCB->setEnabled(enabled);
    tableLB->setEnabled(enabled);
    if( !enabled ) insRB->setChecked(true);
}

void ImportBox::handleImportFiles()
{
    setImportOptionsEnabled(true);
    if( m_impFileSeq.numberOfElements() == 0 ) return;    
    else if (m_impFileSeq.numberOfElements() == 1 ) fileNameDropZone->setText(m_impFileSeq.elementAtPosition(1));
    else
    {
        fileNameDropZone->setText("["+GString(m_impFileSeq.numberOfElements())+" files to import]");
        setImportOptionsEnabled(false);
    }
    setImportTypeFromFileType(m_impFileSeq.elementAtPosition(1));
    setComboBoxesFromFile(m_impFileSeq.elementAtPosition(1));
}


int ImportBox::canMapToTable(GString input)
{
    GString schema = schemaFromFile(input);
    GString table = tableFromFile(input);
    GString cmd;
    if( m_pDSQL->getDBType() == POSTGRES )
    {
        cmd = "Select count(*) from information_schema.tables where upper(table_schema)='"+schema.upperCase()+"' and upper(table_name)='"+table.upperCase()+"'";
    }
    else cmd = "Select count(*) from syscat.tables where translate(tabschema)='"+schema.upperCase()+"' and translate(tabname)='"+table.upperCase()+"'";
    m_pDSQL->initAll(cmd);

    if( m_pDSQL->rowElement(1,1).asInt() != 1 ) return 0;
    return 1;
}

GString ImportBox::tableFromFile(GString file)
{
    if( file.occurrencesOf(".") == 0 ) return  "";
    file = Helper::fileNameFromPath(file);
    GSeq<GString> seq = file.split('.');
    if( seq.numberOfElements() >= 2 ) return seq.elementAtPosition(2);
    return "";
}

GString ImportBox::typeFromFile(GString file)
{
    if( file.occurrencesOf(".") < 2 ) return  "";
    file = Helper::fileNameFromPath(file);
    GSeq<GString> seq = file.split('.');
    if( seq.numberOfElements() >= 3 ) return seq.elementAtPosition(3);
    return "";
}

GString ImportBox::schemaFromFile(GString file)
{
    if( file.occurrencesOf(".") == 0 ) return  "";
    file = Helper::fileNameFromPath(file);
    return file.subString(1, file.indexOf(".")-1);
}


void ImportBox::filesDropped()
{    
    GString ret = setFilesToImport(fileNameDropZone->fileList());
    if( ret != "OK" )
    {
        if( ret.length() ) msg(ret);
    }
}

void ImportBox::setComboBoxesFromFile(GString input)
{
    if( !input.length() ) return;
    GString schema = schemaFromFile(input);
    GString table = tableFromFile(input);
    GString cmd = "Select count(*) from syscat.tables where translate(tabschema)='"+schema.upperCase()+"' and translate(tabname)='"+table.upperCase()+"'";
    m_pDSQL->initAll(cmd);
    if( m_pDSQL->rowElement(1,1).asInt() != 1 )
    {
        GString type = typeFromFile(input).upperCase();
        if( type == "IXF" ) tableNameLE->setText(schema+"."+table);
        return;
    }

    //if( QMessageBox::question(this, "PMF Import", "Filename suggests target table "+schema+"."+table+"\nImport?", QMessageBox::Yes, QMessageBox::No) != QMessageBox::Yes ) return;

    deb(__FUNCTION__, "calling fill(1)");
    int index = schemaCB->fill(m_pDSQL, schema, 0);
    if( index < 0 )
    {
        deb(__FUNCTION__, "calling fill(2)");
        schemaCB->fill(m_pDSQL, currentSchema, m_iHideSysTables);
        index = schemaCB->fill(m_pDSQL, schema, 0);
    }
    if( index < 0 ) return;

    fillLB(schemaCB->itemText(index));
    currentSchema = schemaCB->itemText(index);
    QListWidgetItem *pItem;
    QList<QListWidgetItem*> items = tableLB->findItems(table, Qt::MatchCaseSensitive);
    if( items.count() ==  0 ) items = tableLB->findItems(table, Qt::MatchFixedString);
    if( items.count() == 1 )
    {
        pItem = items.at(0);
        tableLB->setCurrentItem(pItem);
        tableNameLE->setText(schema+"."+table);
    }
}

int ImportBox::hasGeneratedColumns()
{
    PmfTable pmfTable(m_pDSQL, currentTable);
    if( m_pDSQL->getDBType() != ODBCDB::DB2 && m_pDSQL->getDBType() != ODBCDB::DB2ODBC ) return 0;
    for( int i = 1; i <= pmfTable.columnCount(); ++i )
    {
        if( GString(pmfTable.column(i)->misc()).occurrencesOf("GENERATED ALWAYS") ) return 1;
    }
    return 0;
}

int ImportBox::resetGeneratedCols()
{
    if( resetNoneRB->isChecked() ) return 0;

    PmfTable pmfTable(m_pDSQL, currentTable);
    if( m_pDSQL->getDBType() != ODBCDB::DB2 && m_pDSQL->getDBType() != ODBCDB::DB2ODBC ) return 0;

    GString outMsg, err;

    m_pDSQL->initAll("select * from "+currentTable+" fetch first 1 rows only");
    if( m_pDSQL->numberOfRows() > 0 )
    {
        outMsg = "WARNING:\nTable is not empty, resetting GEN. ALWAYS columns may cause havoc.\n\nContinue?";
        if( QMessageBox::question(this, "PMF", outMsg, QMessageBox::Yes, QMessageBox::No) != QMessageBox::Yes )
        {
            return 1;
        }
    }

    for( int i = 1; i <= pmfTable.columnCount(); ++i )
    {
        if( GString(pmfTable.column(i)->misc()).occurrencesOf("GENERATED ALWAYS") )
        {
            GString start = pmfTable.column(i)->misc();
            if( start.occurrencesOf("(START WITH ") )
            {
                start = start.subString(start.indexOf("(START WITH ")+12, start.length()).strip();
                start = start.subString(1, start.indexOf(",")-1);
                GString cmd = "ALTER TABLE "+currentTable+" ALTER COLUMN " +pmfTable.column(i)->colName()+" RESTART WITH "+start;
                outMsg = "Column "+pmfTable.column(i)->colName()+" is GENERATED ALWAYS. Do you want to restart the counter, beginning with ["+start+"]?";

                if( resetAllRB->isChecked() )
                {
                    err = m_pDSQL->initAll(cmd);
                    if(err.length())msg(err);
                }
                else if( QMessageBox::question(this, "PMF", outMsg, QMessageBox::Yes, QMessageBox::No) == QMessageBox::Yes )
                {
                    err = m_pDSQL->initAll(cmd);
                    if(err.length())msg(err);
                }
            }
        }
    }
    return 0;
}

void ImportBox::deb(GString fnName, GString txt)
{
    
	if( m_pGDeb ) m_pGDeb->debugMsg(GStuff::GetTime()+"  ImportBox", 1, "::"+fnName+" "+txt);
    return;
    printf("DEB:Import %s> %s\n", (char*) fnName, (char*) txt);
	#ifdef MAKE_VC
	_flushall();
	#endif
	
}
