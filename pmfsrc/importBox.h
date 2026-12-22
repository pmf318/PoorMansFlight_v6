//
//  This file is part of PMF (Poor Man's Flight), see README.PMF for details
//  Author: Gregor Leipelt (gregor@leipelt.de)  (C) G. Leipelt 2000
//

#include <qapplication.h>
#include <qpushbutton.h>
#include <qlineedit.h>
#include <qdialog.h>
#include <qlabel.h>
#include <qradiobutton.h>
#include <QListWidget>
#include <gstring.hpp>
#include <gthread.hpp>
#include "threadBox.h"
#include "pmfSchemaCB.h"
#include "gfile.hpp"
#include <qfiledialog.h>
#include <qstring.h>
#include <qfile.h>
#include <qtextstream.h>
#include <qcheckbox.h>
#include <QComboBox>
#include <QDragEnterEvent>
#include <QTextBrowser>

#include <dsqlplugin.hpp>

#include "expImpOptions.h"
#include "pmfDropZone.h"
#include "pmfTable.h"

#ifndef _IMPORTBOX_
#define _IMPORTBOX_

static GString ERR_COL_NUMBER = "Number of columns does not match data";

typedef struct {
    GString fileIn;
    PmfTable* pmfTable;
    int commitCount;
    GString delim;
    int byteaAsFile;
    int xmlAsFile;
    int textAsFile;
    int header;
} IMPORT_PARAMS;


enum IMPORT_TYPE
{
    IMP_FILE_IXF,
    IMP_FILE_DEL,
    IMP_FILE_WSF,
    IMP_FILE_PSQL_OWN,
    IMP_FILE_PSQL_ZIP,
    IMP_FILE_CSV,
    IMP_FILE_MARIADB,
    IMP_FILE_UNKNOWN
};

class ImportBox : public QDialog
{
    class ImportThread : public GThread
    {

    public:
        virtual void run();
        void setOwner( ImportBox * aImport ) { myImport = aImport; }
        void setArgs(IMPORT_PARAMS * pParams){ _pParams = pParams; }
        void setArgs(GFile *fIn, PmfTable* pmfTable, int commitCount,  GString delim, int byteaAsFile, int xmlAsFile, int header)
        {
            _fIn = fIn; _pmfTable = pmfTable; _commitCount = commitCount; _delim = delim; byteaAsFile = byteaAsFile, _xmlAsFile = xmlAsFile; _header = header;
        }
        IMPORT_PARAMS * getParams(){ return _pParams; }


    private:
        IMPORT_PARAMS *_pParams;
        ImportBox * myImport;
        GFile *_fIn;
        PmfTable* _pmfTable;
        int _commitCount;
        GString _delim;
        int _byteaAsFile;
        int _xmlAsFile;
        int _header;
    };


    Q_OBJECT
public:

    ImportBox(DSQLPlugin* pDSQL, QWidget *parent, GString currentSchema, GString currentTable, GString *prevDir, int hideSysTabs = 0);
    ~ImportBox();
    short fillLB(GSeq <GString> * tableNameSeq);
    void setSchema(GString schema);
    void callImport(GString fullPath);
    void startImport();
    void startDB2Import();
    void startDB2CsvImport();
    void startPGSQLImport();
    void startCsvImport(IMPORT_TYPE impType);
    void setImportTypeFromFileType(GString file);
    GString setFilesToImport(GSeq<GString> fileSeq);
    void setGDebug(GDebug * pGDeb){ m_pGDeb = pGDeb; }

protected:
    void closeEvent(QCloseEvent* );
    void keyPressEvent(QKeyEvent *event);

private slots:
    void OKClicked();
    void CancelClicked();
    void getFileClicked();
    void deleteErrLog();
    void schemaSelected(int index);
    void versionCheckTimerEvent();
    void optionSelected();
    void typeSelected();
    void optionsClicked();
    void filesDropped();

private:

    QFont f;
    QLineEdit *tableNameLE;
    PmfDropZone *fileNameDropZone;
    int m_sqlErc;
    GString m_sqlErrTxt;
    GString m_strLogFile;
    void displayLog();
    GString newCodePage(GString path);
    bool isHADRorLogArchMeth();
    void runLoadChecks();
    void createExpImpOptions();
    GString getTargetTable();    
    GString tableFromFile(GString file);
    GString schemaFromFile(GString file);
    GString typeFromFile(GString file);
    int canMapToTable(GString table);
    IMPORT_TYPE importTypeFromFile(GString file);
    int checkForSameImportType(GSeq<GString> *fileSeq);
    int showMultiImport(GSeq<GString> *fileSeq);
    void handleImportFiles();
    void setComboBoxesFromFile(GString input);
    void setImportOptionsEnabled(bool enabled);
    int resetGeneratedCols();
    int m_iHideSysTables;
    int hasGeneratedColumns();

    GString createPgsqlOwnInsertCmd(PmfTable * pmfTable, GString line);
    GString createPgsqlCsvInsertCmd(GString path, PmfTable * pmfTable, GString line, GString delim, int byteaAsFile, int xmlAsFile, int textAsFile);

    GString createDb2CsvInsertCmd(PmfTable * pmfTable, GString line, GString delim, int byteaAsFile, int xmlAsFile);
    void writeLog(GString msg);
    int loadFileIntoBuf(GString fileName, char* fileBuf, int* size);
    int loadFileIntoBuf(GString fileName, GString path, GString* data);
    int runCsvChecks(PmfTable * pmfTable, GString line, GString delim);
    void startMariadbImport();
    GString readFromCompressedSource(GString inputFile);
//    void runSqlInserts(GFile *fIn, PmfTable* pmfTable, int commitCount,  GString delim, int byteaAsFile, int xmlAsFile, int header);
//    void runSqlInserts(IMPORT_TYPE type);
    void deb(GString fnName, GString txt);

    GString iSchema;
    QPushButton * ok, * cancel, *getFileB, *delLog;
    QButtonGroup * formGroup, * typeGroup, *actionGroup;
    QRadioButton * ixfRB, *delRB, *wsfRB, *crtRB, *insRB, *updRB, *replRB, *repCrRB, *importRB, *loadRB, *csvRB, *psqlRB;
    QRadioButton *resetAllRB, *resetNoneRB, *resetAskRB;
    QPushButton * optionsB;
    QListWidget* tableLB;
    //QTextBrowser * errorLB;
    QTextEdit * errorLB;
    GString currentSchema, currentTable;
    PmfSchemaCB * schemaCB;
    void fillLB(GString schema, GString table = "");
    void msg(QString message){QMessageBox::information(this, "Import", message);  return;}
    GString *m_gstrPrevDir;
    ImportThread * aThread;
    ThreadBox * tb;
    QTimer *timer;
    void setWhatsThisText();
    DSQLPlugin* m_pDSQL;
    GDebug * m_pGDeb;
    void setButtons();
    ExpImpOptions * m_pExpImpOptions;
    GString m_importMsg;
    GSeq<GString> m_impFileSeq;

};

#endif
