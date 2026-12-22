//
//  This file is part of PMF (Poor Man's Flight), see README.PMF for details
//  Author: Gregor Leipelt (gregor@leipelt.de)  (C) G. Leipelt
//

#ifndef _POSTGRES_
#include <postgres.hpp>
#endif

#include <QVariant>
#include <QStringList>
#include <QDebug>
#include <QUuid>
#include <QMessageBox>

#include <idsql.hpp>
#include <gdebug.hpp>
#include <gfile.hpp>
#include <gstuff.hpp>




#include <fstream>
#include "pmf_pgsql_def.hpp"
#ifdef MAKE_VC
/////#include <windows.h>
#endif

#ifndef max
  #define max(A,B) ((A) >(B) ? (A):(B))
#endif

///////////////////////////////////////////
//Global static instance counter.
//Each instance saves its private instance value in m_iMyInstance.
static int m_postgresobjCounter = 0;
static int m_postgresConnectionCounter = 0;

#define XML_MAX 250



/***********************************************************************
 * This class can either be instatiated or loaded via dlopen/loadlibrary
 ***********************************************************************/

//Define functions with C symbols (create/destroy instance).
#ifndef MAKE_VC
extern "C" postgres* create()
{
    //printf("Calling postgres creat()\n");
    return new postgres();
}
extern "C" void destroy(postgres* pODBCSQL)
{
   if( pODBCSQL ) delete pODBCSQL ;
}
#else
extern "C" __declspec( dllexport ) postgres* create()
{
    //printf("Calling postgres creat()\n");
    _flushall();
    return new postgres();
}
extern "C" __declspec( dllexport ) void destroy(postgres* pODBCSQL)
{
    if( pODBCSQL ) delete pODBCSQL ;
}
#endif
/***********************************************************
 * CLASS
 **********************************************************/

postgres::postgres(postgres const &o)
{
    m_postgresobjCounter++;
    m_iMyInstance = m_postgresobjCounter;


    m_pGDB = o.m_pGDB;
    deb("CopyCtor start");
    deb("CopyCtor copying from instance ["+GString(o.m_iMyInstance)+"]");
    m_iNumberOfRows = 0;
    m_iNumberOfColumns = 0;
    m_pRes = NULL;
    m_iLastSqlCode = 0;
    m_iTruncationLimit = 500;


    m_odbcDB  = POSTGRES;
    m_iReadUncommitted = o.m_iReadUncommitted;
    m_strCurrentDatabase = o.m_strCurrentDatabase;
    m_iIsTransaction = o.m_iIsTransaction;
    m_strDB = o.m_strDB;
    m_strHost = o.m_strHost;
    m_strPWD = o.m_strPWD;
    m_strUID = o.m_strUID;
    m_strOptions = o.m_strOptions;
    m_strPort  = o.m_strPort;
    m_strEncoding = o.m_strEncoding;
    m_strPwdCmd = o.m_strPwdCmd;
    m_strLastError = o.m_strLastError;

    deb("CopyCtor, orgPort: "+GString(o.m_strPort)+", new: "+GString(m_strPort));
    m_iReadClobData = o.m_iReadClobData;
    m_strCurrentDatabase = o.m_strCurrentDatabase;
    m_strLastSqlSelectCommand = o.m_strLastSqlSelectCommand;

    GString db, uid, pwd;
    o.getConnData(&db, &uid, &pwd);

    //m_pgConn = o.m_pgConn;
    deb("CopyCtor: calling connect, connection data: "+m_strDB+", uid: "+m_strUID+", host: "+m_strHost+", port: "+GString(m_strPort));
    CON_SET cs;
    cs.DB = m_strDB;
    cs.UID = m_strUID;
    cs.PWD = m_strPWD;
    cs.Host = m_strHost;
    cs.Port = m_strPort;
    cs.Options = m_strOptions;
    cs.PwdCmd = m_strPwdCmd;
    //printf("Connecting slot for instance %i\n", m_iMyInstance);
#ifdef  QT4_DSQL
    m_pParent = o.m_pParent;
    m_slotName = o.m_slotName;
    if( m_pParent) QObject::connect(this, SIGNAL(sendMessage(GString)), m_pParent, m_slotName);
#endif
    fillReservedKeySeq();
    this->connectInternal(&cs);
    //if( m_strPWD != o.m_strPWD ) o.m_strPWD = m_strPWD;
    deb("Copy CTor set encoding: "+o.m_strEncoding);
    //if( m_strCurrentDatabase.length() ) this->initAll("USE "+m_strCurrentDatabase);
    //!!TODO
//    if( m_iReadUncommitted ) readRowData("set transaction isolation level read uncommitted");
//    else readRowData("set transaction isolation level REPEATABLE READ");
    deb("Copy CTor done");
}
#ifdef  QT4_DSQL
postgres::postgres(QObject *)
#else
postgres::postgres()
#endif
{
#ifdef  QT4_DSQL
    m_pParent = nullptr;
    m_slotName = nullptr;
#endif

    m_postgresobjCounter++;
    m_iTruncationLimit = 500;
    m_iMyInstance = m_postgresobjCounter;
    m_iNumberOfRows = 0;
    m_iNumberOfColumns = 0;

    m_iLastSqlCode = 0;
    m_iIsTransaction = 0;
    m_odbcDB  = POSTGRES;

    m_strDB ="";
    m_strUID ="";
    m_strPWD = "";
    m_strHost = "localhost";
    m_strPort = "5432";
    m_strEncoding = "";
    m_strOptions = "";
    m_strPwdCmd = "";

    m_pGDB = NULL;
    m_strLastSqlSelectCommand = "";
    m_iReadUncommitted = 0;
    m_iReadClobData = 0;
    m_strCurrentDatabase = "";
    m_pgConn = NULL;
    m_pRes = NULL;
    fillReservedKeySeq();
    //printf("postgres[%i]> DefaultCtor done. Port: %i\n", m_iMyInstance, m_iPort );
}
postgres* postgres::clone() const
{
    //if( _pwdFromCmd.length() ) m_strPWD = _pwdFromCmd;
    postgres * newInstance = new postgres(*this);    
    return newInstance;
}

postgres::~postgres()
{
    deb("Dtor start, current count: "+GString(m_postgresobjCounter));
    disconnectInternal();

    m_postgresobjCounter--;
    printf("ConnCount (dtor): %i\n", m_postgresConnectionCounter);
    //m_IDSQCounter--;
    deb("Dtor, clearing RowData...");
    clearSequences();
    deb("Dtor done, current count: "+GString(m_postgresobjCounter));
}

GString postgres::getDBTypeName()
{
    return _POSTGRES;
}

int postgres::getConnData(GString * db, GString *uid, GString *pwd) const
{
    *db = m_strDB;
    *uid = m_strUID;
    *pwd = m_strPWD;
    return 0;
}



GString postgres::connect(GString db, GString uid, GString pwd, GString host, GString port)
{
    deb("::connect, connect to DB: "+db+", uid: "+uid+", host: "+host+", port: "+port);
    uid = uid.stripLeading('\'').stripTrailing('\'');
    if( uid.occurrencesOf(' ') ) uid = "'"+uid+"'";
    CON_SET cs;
    cs.DB = db;
    cs.UID = uid;
    cs.PWD = pwd;
    cs.Host = host;
    cs.Port = port;
    m_strPort = port;
    m_strDB = db;
    m_strHost = host;
    m_strPWD = pwd;
    m_strUID = uid;


    deb("::connect (std), user out: "+uid);
    m_pgConn = PQsetdbLogin(host, port, "", "", db, uid, pwd);    
    if (PQstatus(m_pgConn) != CONNECTION_OK)
    {
        GString err = PQerrorMessage(m_pgConn);
        deb("::connect (std), conn failed, trying connSet");
        return this->connectInternal(&cs);
    }
    else m_postgresConnectionCounter++;
    printf("ConnCount (5): %i\n", m_postgresConnectionCounter);
    return "";
}

GString postgres::connectInternal(CON_SET * pCs)
{

    m_pgConn = NULL;
    m_strDB = pCs->DB;
    m_strUID = pCs->UID;
    m_strUID = m_strUID.stripLeading('\'').stripTrailing('\'');
    if( m_strUID.occurrencesOf(' ') ) m_strUID = "'"+m_strUID+"'";
    m_strPWD = pCs->PWD;
    m_strHost = pCs->Host;
    if( pCs->Port.strip().length() == 0) pCs->Port = "5432";
    m_strPort = pCs->Port;
    m_strCurrentDatabase = pCs->DB;
    m_strOptions = pCs->Options;
    m_strPwdCmd = pCs->PwdCmd;


    GString connString = createConnectionString(pCs);
    clearPgRes();
    m_pgConn = PQconnectdb(connString);
    //deb("pgconn ptr: "+GString(val));

    deb("::connect (ConnSet), connection data: "+connString);

    if (PQstatus(m_pgConn) != CONNECTION_OK)
    {
        if( _pwdFromCmd.length() ) pCs->PWD = _pwdFromCmd;
        m_strLastError = reconnectInternal(pCs);
        deb("::connect (ConnSet), tried reconnect, got err: "+m_strLastError);
    }
    if (PQstatus(m_pgConn) != CONNECTION_OK)
    {
        //GString err = PQerrorMessage(m_pgConn);

        //this->sqlErrInternal();
        //m_pgConn = NULL;
        deb("::connect (ConnSet), connection failed. Status: "+GString(PQstatus(m_pgConn))+", reurning "+m_strLastError);
        return m_strLastError;
    }
    else m_postgresConnectionCounter++;
    printf("ConnCount (1): %i\n", m_postgresConnectionCounter);
    if( m_strEncoding.length()) PQexec(m_pgConn, "SET CLIENT_ENCODING TO '"+m_strEncoding+"'; ");
    return "";
}


GString postgres::connect(CON_SET * pCs)
{
    return connectInternal(pCs);
}

GString postgres::createConnectionString(CON_SET * pCs)
{
    GString out  = "host="+pCs->Host;
    if( pCs->DB.strip().length() > 0 ) out += " dbname="+pCs->DB;
    out += " user="+m_strUID;
    out += " port="+pCs->Port;
    if( pCs->Options.length() ) out += pCs->Options;
    deb("::createConnectionString (ConnSet), connection data: "+out);
    out += " password="+pCs->PWD;
    return out;
}

GString postgres::reconnect(CON_SET *pCS)
{
    return reconnectInternal(pCS);
}

GString postgres::reconnectInternal(CON_SET *pCS)
{
    deb("reconnecting and closing...check connn...");
    if( m_pgConn == NULL )
    {
        deb("reconnecting: Already disconnected.");
    }
    else
    {
        deb("reconnecting and closing...calling PQfinish...");
        GString hst = PQhost(m_pgConn);

        int stat = PQstatus(m_pgConn);
        int trStat = PQtransactionStatus(m_pgConn);
        GString err = PQerrorMessage(m_pgConn);
        deb("Disconnecting and closing...host: "+hst+", stat:"+GString(stat)+", trStat: "+GString(trStat)+", err: "+err);
    }
    PQfinish(m_pgConn);
    m_pgConn = NULL;


    GString connString = createConnectionString(pCS);
    m_pgConn = PQconnectdb(connString);
    //deb("pgconn ptr: "+GString(val));
    if (PQstatus(m_pgConn) == CONNECTION_OK  )
    {
        deb("::reconnect OK");
        printf("ConnCount (2): %i\n", m_postgresConnectionCounter);
        m_strPWD = _pwdFromCmd = pCS->PWD;
        if( m_strEncoding.length()) PQexec(m_pgConn, "SET CLIENT_ENCODING TO '"+m_strEncoding+"'; ");
        return "";
    }
    //Try again with pwdCMD
    if ( pCS->PwdCmd.length() )
    {
        GString res, err;
        printf("Calling runSystemCmd\n");
#ifdef  QT4_DSQL
        emit sendMessage("Please wait: Reconncting...");
#endif
        GStuff::runSystemCmd(pCS->PwdCmd, res, err);
        pCS->PWD = m_strPWD = _pwdFromCmd = res;
        deb("::reconnect, trying with pwdCMD...");
        connString = createConnectionString(pCS);
        m_pgConn = PQconnectdb(connString);
        if (PQstatus(m_pgConn) == CONNECTION_OK  )
        {
            deb("::reconnect OK");
            printf("ConnCount (3): %i\n", m_postgresConnectionCounter);
            if( m_strEncoding.length()) PQexec(m_pgConn, "SET CLIENT_ENCODING TO '"+m_strEncoding+"'; ");
            return "";
        }
        else return this->sqlErrInternal();
    }

    //No luck
    m_strLastError = this->sqlErrInternal();
    m_pgConn = NULL;
    //m_strLastError = PQerrorMessage(m_pgConn);
    printf("ConnCount (4): %i\n", m_postgresConnectionCounter);
    return m_strLastError;
}

int postgres::disconnect()
{
    return disconnectInternal();
}

int postgres::disconnectInternal()
{

    deb("Disconnecting and closing...");
    if( !m_pgConn ) return 0;
    deb("Disconnecting and closing...calling PQClear...");
    clearPgRes();
    deb("Disconnecting and closing...check connn...");
    if( m_pgConn == NULL )
    {
        deb("Disconnect: Already disconnected.");
    }
    else
    {
        deb("Disconnecting and closing...calling PQfinish...");
        GString hst = PQhost(m_pgConn);

        int stat = PQstatus(m_pgConn);
        int trStat = PQtransactionStatus(m_pgConn);
        GString err = PQerrorMessage(m_pgConn);
        deb("Disconnecting and closing...host: "+hst+", stat:"+GString(stat)+", trStat: "+GString(trStat)+", err: "+err);
        PQfinish(m_pgConn);
        deb("Disconnecting done");
        m_pgConn = NULL;
    }
    deb("Disconnecting and closing...done.");
    m_postgresConnectionCounter--;
    printf("ConnCount (disconnect): %i\n", m_postgresConnectionCounter);
    return 0;
}


GString postgres::initAllInternal(GString message, long maxRows,  int getLen, int readClobs)
{    
    deb("::initAll, start. msg: "+message);
    GRowHdl * pRow;

    resetAllSeq();

    m_strLastSqlSelectCommand = message;
    m_iNumberOfRows = 0;
    m_iLastSqlCode = 0;
    if( !m_pgConn ) return "Not connected.";



    GString firstWord = message.stripLeading(' ').stripLeading('\t');
    if( firstWord.subString(1, 6).upperCase() != "SELECT" )
    {
        m_pRes = PQexec(m_pgConn, message);
        if (PQresultStatus(m_pRes) == PGRES_COMMAND_OK)
        {
            clearPgRes();
            return "";
        }
        else
        {
            sqlError();
            if(m_strLastError.length()) return m_strLastError;
        }
    }
    else
    {
        if( maxRows >= 0 )  message = message + " LIMIT "+GString(maxRows);
    }

    // PQexec(m_pgConn, message); will fetch EVERYTHING,including LARGE bytea - this is completely dumb.
    // We rewrite the SELECT and do somthing like "if( bytea ) -> select substring(bytea)"
    // This prevents bytea ols from being FULLY transferred to the client.
    tryFastCursor(message);

    m_pRes = PQexec(m_pgConn, "FETCH ALL in myCRS");
    if (PQresultStatus(m_pRes) != PGRES_TUPLES_OK)
    {
        return sqlError();
    }
    if( getLen )
    {
        for(int i = 1; i <= m_iNumberOfColumns; ++i ) sqlLenSeq.add(hostVariable(i).length()+1);
    }
    GString data;
    long maxLen;

    for (int i = 0; i < PQntuples(m_pRes); i++)
    {
        pRow = new GRowHdl;
        for (int j = 0; j < m_iNumberOfColumns; j++)
        {

            if( PQgetisnull(m_pRes, i, j) ) data = "NULL";
            else if( sqlType(j+1) == BYTEA_PMF ) data = "@DSQL@BLOB";
            else if( sqlType(j+1) == TEXT_PMF && !readClobs ) data = "@DSQL@CLOB";
            else if( isXMLCol(j+1) ) data = "@DSQL@XML";
            else if( isNumType(j+1) ) data = PQgetvalue(m_pRes, i, j);
            else if( sqlType(j+1) == BOOL_PMF )
            {
                data = GString(PQgetvalue(m_pRes, i, j)).strip("'");
                data = data == "t" ? "'true'" : "'false'";
            }
            else data = "'"+GString(PQgetvalue(m_pRes, i, j))+"'";

            pRow->addElement(data);
            //pRow->addElement(data);
            if( getLen )
            {
                maxLen = max((signed) data.strip("'").strip().length()+1, sqlLenSeq.elementAtPosition(j+1));
                sqlLenSeq.replaceAt(j+1, maxLen);
            }
        }

        if( maxRows > 0 && m_iNumberOfRows >= maxRows ) break;
        m_iNumberOfRows++;
        allRowsSeq.add( pRow );
    }
    m_pRes = PQexec(m_pgConn, "CLOSE myCRS");

    m_pRes = PQexec(m_pgConn, "END");

    return sqlError();
}

GString postgres::getConstraint(GString sqlCmd)
{
    GString tmp = sqlCmd;
    int start = tmp.upperCase().indexOf(" FROM ");
    if( start > 0 ) return sqlCmd.subString(start, sqlCmd.length()).strip();
    return "";
}

int postgres::tryFastCursor(GString sqlCmd)
{
    GString outerSelect = fillHostVarSeq(sqlCmd);
    GString tryCmd = outerSelect + " FROM ("+sqlCmd +") as XYZ";


    m_pRes = PQexec(m_pgConn, "BEGIN");
    tryCmd = "DECLARE myCRS CURSOR FOR "+tryCmd;
    m_pRes = PQexec(m_pgConn, tryCmd);
    if (PQresultStatus(m_pRes) == PGRES_COMMAND_OK)
    {
        return 0;
    }
    m_pRes = PQexec(m_pgConn, "END");

    m_pRes = PQexec(m_pgConn, "BEGIN");    
    tryCmd = "DECLARE myCRS CURSOR FOR "+sqlCmd;
    m_pRes = PQexec(m_pgConn, tryCmd);
    if (PQresultStatus(m_pRes) != PGRES_COMMAND_OK)
    {
        sqlError();
        m_pRes = PQexec(m_pgConn, "END");
        clearPgRes();
        return 1;
    }
    clearPgRes();
    return 0;
}


GString postgres::fillHostVarSeq(GString message)
{
    deb("fillHostVarSeq start");
    GString hostVar;
    m_pRes = PQexec(m_pgConn, "BEGIN");

    message = "DECLARE myCRS CURSOR FOR "+message;
    m_pRes = PQexec(m_pgConn, message);

    if (PQresultStatus(m_pRes) != PGRES_COMMAND_OK)
    {
        sqlError();
        clearPgRes();
        m_pRes = PQexec(m_pgConn, "END");
        return m_strLastError;
    }
    m_iNumberOfColumns = PQnfields(m_pRes);
    m_pRes = PQexec(m_pgConn, "FETCH FORWARD 0 from myCRS");
    if (PQresultStatus(m_pRes) != PGRES_TUPLES_OK)
    {
        GString err = sqlError();
        m_pRes = PQexec(m_pgConn, "CLOSE myCRS");
        m_pRes = PQexec(m_pgConn, "END");
        return err;
    }

    GString newSelect = "Select ";
    deb("cols: "+GString(m_iNumberOfColumns));
    m_iNumberOfColumns = PQnfields(m_pRes);
    for (int i = 0; i < m_iNumberOfColumns; i++)
    {
        hostVar = GString(PQfname(m_pRes, i));
        hostVarSeq.add(GString(hostVar).strip("\""));

        //For bytea and xml, this will get replaced with DSQL@BLOB and DSQL@XML in ::initAll
        if( PQftype(m_pRes, i) == PSTGRS_BYTEA )
        {
            //newSelect += "case when "+hostVar+" is null then NULL else 'bta' end, ";
            //newSelect += "'--',";
            newSelect += "substr(\""+hostVar+"\", 1, 1),";
        }
        else if( PQftype(m_pRes, i) == PSTGRS_XML )
        {
//            //newSelect += "case when "+hostVar+" is null then NULL else 'xml' end, ";
            newSelect += "substr(cast(\""+hostVar+"\" as text), 1, 1),";
        }
        else newSelect += "\""+GString(PQfname(m_pRes, i))+"\",";

        sqlTypeSeq.add(PQftype(m_pRes, i));
        deb("HostVars: col "+GString(i)+", name: "+GString(PQfname(m_pRes, i))+", type: "+GString(PQftype(m_pRes, i)));
    }
    clearPgRes();
    m_pRes = PQexec(m_pgConn, "CLOSE myCRS");
    m_pRes = PQexec(m_pgConn, "END");
    deb("fillHostVarSeq donw");
    return newSelect.stripTrailing(',');
}


GString postgres::initAllCrs(GString message, long maxRows,  int getLen)
{

    deb("::initAllCrs, start. msg: "+message);

    //message = message.removeAll('\t');
    deb("::initAllCrs, cleaned: "+message);

    GRowHdl * pRow;

    resetAllSeq();

    m_strLastSqlSelectCommand = message;
    m_iNumberOfRows = 0;
    m_iLastSqlCode = 0;
    int isTrunc = 0;
    if( !m_pgConn ) return "Not connected.";

    GString firstWord = message;
    if( firstWord.stripLeading(' ').subString(1, 6).upperCase() != "SELECT" )
    {
        //Bad
        m_pRes = PQexec(m_pgConn, message);
        if (PQresultStatus(m_pRes) == PGRES_COMMAND_OK)
        {
            sqlError();
            return "";
        }
        else
        {
            sqlError();
            if(m_strLastError.length()) return m_strLastError;
        }
    }

    deb("::initAllCrs, calling BEGIN");
    m_pRes = PQexec(m_pgConn, "BEGIN");
    if (PQresultStatus(m_pRes) != PGRES_COMMAND_OK)
    {
        return sqlError();
    }
    deb("::initAllCrs, calling DECLARE");
    message = "DECLARE myCRS CURSOR FOR "+message;
    m_pRes = PQexec(m_pgConn, message);
    if (PQresultStatus(m_pRes) != PGRES_COMMAND_OK)
    {
        sqlError();
        m_pRes = PQexec(m_pgConn, "END");
        return m_strLastError;
    }
    //Bad
    //m_pRes = PQexec(m_pgConn, "FETCH ALL in myCRS");
    deb("::initAllCrs, calling FETCH");
    m_pRes = PQexec(m_pgConn, "FETCH FIRST in myCRS");
    if (PQresultStatus(m_pRes) != PGRES_TUPLES_OK)
    {
        GString err = sqlError();
        PQexec(m_pgConn, "CLOSE myCRS");
        PQexec(m_pgConn, "END");
        return err;
    }
    deb("cols: "+GString(m_iNumberOfColumns));
    m_iNumberOfColumns = PQnfields(m_pRes);
    for (int i = 0; i < m_iNumberOfColumns; i++)
    {

        GString colName = GString(PQfname(m_pRes, i)).strip("\"");
        int colType = PQftype(m_pRes, i);
        if( colName == PSTGRS_ANON_COL ) colType = PSTGRS_ANON_TYPE;
        hostVarSeq.add(colName);
        sqlTypeSeq.add(colType);

        deb("HostVars: col "+GString(i)+", name: "+colName+", type: "+GString(colType));
    }
    if( getLen )
    {
        for(int i = 1; i <= m_iNumberOfColumns; ++i ) sqlLenSeq.add(hostVariable(i).length()+1);
    }
    GString data;
    long maxLen;
    while(1)
    {
        if( PQntuples(m_pRes) == 0 ) break;
        pRow = new GRowHdl;
        for (int j = 0; j < m_iNumberOfColumns; j++)
        {
            isTrunc = 0;
            //int size = PQfsize(m_pRes, j);
            int length = PQgetlength(m_pRes, 0, j);

            if( PQgetisnull(m_pRes, 0, j) ) data = "NULL";
            else if( sqlType(j+1) == BYTEA_PMF ) data = "@DSQL@BLOB";
            else if( sqlType(j+1) == TEXT_PMF && !m_iReadClobData && length > 210)
            {
                data = "'"+GString(PQgetvalue(m_pRes, 0, j)).subString(1, 200)+"..."+"'";
                isTrunc = 1;
            }
            //else if( sqlType(j+1) == TEXT_PMF && !m_iReadClobData && !columnFunctionSeq.contains(PQfname(m_pRes, j)) && length > 300) data = "@DSQL@CLOB";
            //else if( sqlType(j+1) == TEXT_PMF && !m_iReadClobData ) data = "@DSQL@CLOB";
            //else if( isXMLCol(j+1) ) data = "@DSQL@XML";
            else if( isXMLCol(j+1) && !m_iReadClobData && length > 210 )
            {
                data = "'"+GString(PQgetvalue(m_pRes, 0, j)).subString(1, 200)+"..."+"'";
                isTrunc = 1;
            }
            else if( isNumType(j+1) ) data = PQgetvalue(m_pRes, 0, j);
            else if( sqlType(j+1) == BOOL_PMF )
            {
                data = GString(PQgetvalue(m_pRes, 0, j)).strip("'");
                data = data == "t" ? "'true'" : "'false'";
            }
            else data = "'"+GString(PQgetvalue(m_pRes, 0, j))+"'";
#ifndef UTF8_IN_GUI
            data = data.fromUtf8();
#endif
            pRow->addElement(data);
            pRow->rowElement(j+1)->isTruncated = isTrunc;

            if( getLen )
            {
                maxLen = max((signed) data.strip("'").strip().length()+1, sqlLenSeq.elementAtPosition(j+1));
                sqlLenSeq.replaceAt(j+1, maxLen);
            }
        }

        if( maxRows >= 0 && m_iNumberOfRows >= maxRows ) break;
        m_iNumberOfRows++;
        allRowsSeq.add( pRow );
        m_pRes = PQexec(m_pgConn, "FETCH NEXT in myCRS");
        if (PQresultStatus(m_pRes) != PGRES_TUPLES_OK)
        {
            GString err = sqlError();
            PQexec(m_pgConn, "CLOSE myCRS");
            PQexec(m_pgConn, "END");
            return err;
        }
        if( PQntuples(m_pRes) == 0 ) break;
    }
    m_pRes = PQexec(m_pgConn, "CLOSE myCRS");
    m_pRes = PQexec(m_pgConn, "END");
    return sqlError();
}

GString postgres::initAll(GString message, long maxRows,  int getLen)
{

#ifndef UTF8_IN_GUI
    message = message.toUtf8();
#endif
    return initAllCrs(message, maxRows, getLen);

    deb("::initAll, start. msg: "+message);

    GRowHdl * pRow;

    resetAllSeq();

    m_strLastSqlSelectCommand = message;
    m_iNumberOfRows = 0;
    m_iLastSqlCode = 0;
    if( !m_pgConn ) return "Not connected.";

    GString firstWord = message;
    if( firstWord.stripLeading(' ').subString(1, 6).upperCase() != "SELECT" )
    {
        //Bad
        m_pRes = PQexec(m_pgConn, message);
        if (PQresultStatus(m_pRes) == PGRES_COMMAND_OK)
        {
            sqlError();
            return "";
        }
        else
        {
            sqlError();
            if(m_strLastError.length()) return m_strLastError;
        }
    }

    m_pRes = PQexec(m_pgConn, "BEGIN");
    if (PQresultStatus(m_pRes) != PGRES_COMMAND_OK)
    {
        return sqlError();
    }

    clearPgRes();


    message = "DECLARE myCRS CURSOR FOR "+message;
    m_pRes = PQexec(m_pgConn, message);
    if (PQresultStatus(m_pRes) != PGRES_COMMAND_OK)
    {
        sqlError();
        m_pRes = PQexec(m_pgConn, "END");
        clearPgRes();
        return m_strLastError;
    }
    clearPgRes();
    //Bad
    m_pRes = PQexec(m_pgConn, "FETCH ALL in myCRS");
    //m_pRes = PQexec(m_pgConn, "FETCH FIRST in myCRS");
    if (PQresultStatus(m_pRes) != PGRES_TUPLES_OK)
    {
        return sqlError();
    }
    deb("cols: "+GString(m_iNumberOfColumns));
    m_iNumberOfColumns = PQnfields(m_pRes);
    for (int i = 0; i < m_iNumberOfColumns; i++)
    {
        hostVarSeq.add(GString(PQfname(m_pRes, i)).strip("\""));
        sqlTypeSeq.add(PQftype(m_pRes, i));

        deb("HostVars: col "+GString(i)+", name: "+GString(PQfname(m_pRes, i))+", type: "+GString(PQftype(m_pRes, i)));
    }


    if( getLen )
    {
        for(int i = 1; i <= m_iNumberOfColumns; ++i ) sqlLenSeq.add(hostVariable(i).length()+1);
    }
    GString data;
    long maxLen;
    //while (PQresultStatus(m_pRes) == PGRES_TUPLES_OK)
    for (int i = 0; i < PQntuples(m_pRes); i++)
    {
        pRow = new GRowHdl;
        for (int j = 0; j < m_iNumberOfColumns; j++)
        {

            if( PQgetisnull(m_pRes, i, j) )data = "NULL";
            else if( isLOBCol(j+1) ) data = "@DSQL@BLOB";
            else if( isNumType(j+1) ) data = PQgetvalue(m_pRes, i, j);
            else data = "'"+GString(PQgetvalue(m_pRes, i, j))+"'";

            pRow->addElement(data);
            if( getLen )
            {
                maxLen = max((signed) data.strip("'").strip().length()+1, sqlLenSeq.elementAtPosition(j+1));
                sqlLenSeq.replaceAt(j+1, maxLen);
            }

        }

        if( maxRows > 0 && m_iNumberOfRows >= maxRows ) break;
        m_iNumberOfRows++;
        allRowsSeq.add( pRow );

    }
    clearPgRes();
    m_pRes = PQexec(m_pgConn, "CLOSE myCRS");

    clearPgRes();
    m_pRes = PQexec(m_pgConn, "END");

    return sqlError();
}

//void postgres::setSimpleColType(enum_field_types type)
//{
//    switch(type)
//    {
//    case MYSQL_TYPE_SHORT:
//    case MYSQL_TYPE_INT24:
//        simpleColTypeSeq.add(CT_INTEGER);
//        break;

//    case MYSQL_TYPE_LONG:
//    case MYSQL_TYPE_DOUBLE:
//    case MYSQL_TYPE_LONGLONG:
//        simpleColTypeSeq.add(CT_LONG);
//        break;

//    case MYSQL_TYPE_NEWDECIMAL:
//        simpleColTypeSeq.add(CT_DECIMAL);
//        break;


//    case MYSQL_TYPE_FLOAT:
//        simpleColTypeSeq.add(CT_FLOAT);
//        break;

//    case MYSQL_TYPE_TIMESTAMP:
//    case MYSQL_TYPE_DATE:
//    case MYSQL_TYPE_TIME:
//    case MYSQL_TYPE_DATETIME:
//    case MYSQL_TYPE_YEAR:
//    case MYSQL_TYPE_NEWDATE:
//    case MYSQL_TYPE_TIMESTAMP2:
//    case MYSQL_TYPE_DATETIME2:
//    case MYSQL_TYPE_TIME2:
//        simpleColTypeSeq.add(CT_DATE);
//        break;

//    case MYSQL_TYPE_NULL:
//    case MYSQL_TYPE_VARCHAR:
//    case MYSQL_TYPE_VAR_STRING:
//    case MYSQL_TYPE_STRING:
//    case MYSQL_TYPE_BIT:
//        simpleColTypeSeq.add(CT_STRING);
//        break;

//    case MYSQL_TYPE_ENUM:
//    case MYSQL_TYPE_SET:

//    case MYSQL_TYPE_TINY_BLOB:
//    case MYSQL_TYPE_MEDIUM_BLOB:
//    case MYSQL_TYPE_LONG_BLOB:
//    case MYSQL_TYPE_BLOB:
//    case MYSQL_TYPE_GEOMETRY:
//        simpleColTypeSeq.add(CT_CLOB);
//        break;

//    default:
//        simpleColTypeSeq.add(CT_STRING);
//        break;
//    }
//}

int postgres::commit()
{
    //m_db.commit();
    return 0;
}

int postgres::rollback()
{
    //m_db.rollback();
    return 0;
}

long  postgres::dataLen(const short & pos)
{
    if( pos < 1 || pos > (short) sqlLenSeq.numberOfElements()) return 0;
    deb("Len at "+GString(pos)+": "+GString(sqlLenSeq.elementAtPosition(pos)));
    return sqlLenSeq.elementAtPosition(pos);
}

int postgres::isDateTime(int pos)
{
    if( pos < 1 || pos > (int)sqlTypeSeq.numberOfElements() ) return 0;
    switch( sqlTypeSeq.elementAtPosition(pos) )
    {
        case DATE_PMF:
        case TIME_PMF:
        case TIMESTAMP_PMF:
        case TIMESTAMPTZ_PMF:
            return 1;
    }
    return 0;
}

int postgres::isNumType(int pos)
{
    if( pos < 1 || pos > (int) sqlTypeSeq.numberOfElements() ) return 0;

    switch( sqlTypeSeq.elementAtPosition(pos) )
    {
        case INT8_PMF:
        case INT2_PMF:
        case INT4_PMF:
        case FLOAT4_PMF:
        case FLOAT8_PMF:
        case INT4ARRAY_PMF:
        case NUMERIC_PMF:
            return 1;
    }
    return 0;
}

int postgres::isXMLCol(int pos)
{
    if( pos < 1 || pos > (int) sqlTypeSeq.numberOfElements() ) return 0;
    if( sqlTypeSeq.elementAtPosition(pos) == PSTGRS_XML ) return 1;
    else return 0;
    //return xmlSeq.elementAtPosition(pos);
}


int postgres::hasForBitData()
{
    return 0;
}
int postgres::isForBitCol(int pos)
{
    if( pos < 1 || (unsigned long)pos > sqlTypeSeq.numberOfElements() ) return 0;
    if( sqlTypeSeq.elementAtPosition(pos) == PSTGRS_UUID ) return 1;
    else return 0;
}
int postgres::isBitCol(int i)
{
    if( i < 1 || (unsigned long)i > sqlBitSeq.numberOfElements() ) return 0;
    return sqlBitSeq.elementAtPosition(i);
}

unsigned int postgres::numberOfColumns()
{
    //deb("::numberOfColumns called");
    return m_iNumberOfColumns;
}

unsigned long postgres::numberOfRows()
{
    return m_iNumberOfRows;
}

int postgres::initRowCrs()
{
    deb("::initRowCrs");
    if( allRowsSeq.numberOfElements() == 0 ) return 1;
    m_pRowAtCrs = allRowsSeq.initCrs();
    return 0;
}
int postgres::nextRowCrs()
{
    if( m_pRowAtCrs == NULL ) return 1;
    m_pRowAtCrs = allRowsSeq.setCrsToNext();
    return 0;
}

GString postgres::dataAtCrs(int col)
{
    if( m_pRowAtCrs == NULL ) return "@CrsNotOpen";
    if( col < 1 || (unsigned long)col > m_pRowAtCrs->elements() ) return "@OutOfReach";
    return m_pRowAtCrs->rowElementData(col);
}

GString postgres::rowElement( unsigned long row, int col)
{
    //Overload 1
    //tm("::rowElement for "+GString(line)+", col: "+GString(col));
    if( row < 1 || row > allRowsSeq.numberOfElements() ) return "@OutOfReach";
    GRowHdl *aRow;
    aRow = allRowsSeq.elementAtPosition(row);
    if( row < 1 || (unsigned long) col > aRow->elements() ) return "OutOfReach";
    return aRow->rowElementData(col);
}
int postgres::positionOfHostVar(const GString& hostVar)
{
    unsigned long i;
    for( i = 1; i <= hostVarSeq.numberOfElements(); ++i )
    {
        if( hostVarSeq.elementAtPosition(i) == hostVar ) return i;
    }
    return 0;
}
GString postgres::rowElement( unsigned long row, GString hostVar)
{
    //Overload 2
    unsigned long pos;
    if( row < 1 || row > allRowsSeq.numberOfElements() ) return "@OutOfReach";
    GRowHdl *aRow;
    aRow = allRowsSeq.elementAtPosition(row);
    pos = positionOfHostVar(hostVar);
    if( pos < 1 || pos > aRow->elements() ) return "OutOfReach";
    return aRow->rowElementData(pos);
}


GString postgres::hostVariable(int col)
{
    //deb("::hostVariable called, col: "+GString(col));
    if( col < 1 || col > (short) hostVarSeq.numberOfElements() ) return "@hostVariable:OutOfReach";
    return hostVarSeq.elementAtPosition(col);
}

GString postgres::currentCursor(GString filter, GString command, long curPos, short , GSeq <GString> *, GSeq <long> *)
{
    deb(__FUNCTION__, "filter: "+filter+", cmd: "+command);
    int rc;


    if( curPos < 0 ) return "CurrentCursor(): POS < 0";
    deb(__FUNCTION__, "done, rc: "+GString(rc));
    return rc ? m_strLastError : GString("");
}

int postgres::sqlCode()
{
    return m_iLastSqlCode;
}

GString postgres::sqlErrInternal()
{
    char* sqlCode = NULL;
    if(m_pRes)
    {
        sqlCode = PQresultErrorField(m_pRes, PG_DIAG_SQLSTATE);
        deb("::sqlCode(1): "+GString(sqlCode));
        if( sqlCode ) printf("ERC: %s\n", sqlCode);
    }

    m_iLastSqlCode = 0;
    deb("::sqlError: m_iLastSqlCode = "+GString(m_iLastSqlCode));
    m_strLastError = PQerrorMessage(m_pgConn);
    deb("::sqlError: m_strLastError = "+GString(m_strLastError));
    if( m_strLastError.length() )
    {
        m_iLastSqlCode = -1;
//        if( m_pgConn) PQfinish(m_pgConn);
//        m_pgConn = NULL;
    }
    //printf("POSTGRES: -------------------------\nError: %s\nLastCmd: %s\n------------------\n", (char*) m_strLastError, (char*) m_strLastSqlSelectCommand);
    deb("FULL: "+m_strLastError+" <-> "+m_strLastSqlSelectCommand);
#ifndef UTF8_IN_GUI
    m_strLastError = m_strLastError.fromUtf8();
#endif
    if( sqlCode )
    {
        deb("::sqlCode(2): "+GString(sqlCode));
        return GString(sqlCode)+": "+m_strLastError;
    }
    return m_strLastError;

}


GString postgres::sqlError()
{
    return sqlErrInternal();
}

int postgres::getTabSchema()
{
    GString cmd = "SELECT DISTINCT(nspname) FROM pg_catalog.pg_namespace ORDER BY nspname";
    //GString cmd = "SELECT distinct table_schema from information_schema.tables where table_catalog='"+m_strCurrentDatabase+"'";
    this->initAll(cmd);
    return 0;
}
int postgres::getTables(GString schema)
{
    GString cmd = "SELECT table_name FROM information_schema.tables where table_schema='"+schema+"' and table_catalog='"+m_strCurrentDatabase+"' order by table_name";
    this->initAll(cmd);
    return 0;
}
void postgres::convToSQL( GString& input )
{
    GStuff::convToSQL(input);
    return;
}

int postgres::getAllTables(GSeq <GString > * tabSeq, GString filter)
{
    PMF_UNUSED(tabSeq);
    PMF_UNUSED(filter);
    /*
    QStringList sl = m_db.tables(QSql::AllTables);
    tabSeq->removeAll();
    for (int i = 0; i < sl.size(); ++i) tabSeq->add(sl.at(i));
    */
    return 0;
}
short postgres::sqlType(const short & col)
{
   if( col < 1 || col > (short) sqlTypeSeq.numberOfElements() ) return -1;
   else return sqlTypeSeq.elementAtPosition(col);
}
short postgres::sqlType(const GString & colName)
{
   for( short i = 1; i <= (short) hostVarSeq.numberOfElements(); ++ i )
   {
      if( hostVarSeq.elementAtPosition(i) == GString(colName).strip("\"") )
      {
          return sqlTypeSeq.elementAtPosition(i);
      }
   }
   return -1;
}
GString postgres::realName(const short & sqlType)
{
    switch(sqlType)
    {
            return "Numeric";
            return "Time";
        default:
            return "'string'";
    }
    return "";
}

int postgres::loadFileIntoBufNoConvert(GString fileName, char** fileBuf, int *size)
{
    FILE * f;
    //Apparently CR/LF is not counted in fread.
    //Even XML sources should be opened with "rb".
    f = GFile::gFopen(fileName, "rb");
    if( f != NULL )
    {
        char* fb;
        int sz;

        deb("::loadFileIntoBuf reading file....");
        fseek(f, 0, SEEK_END);
        sz = ftell(f);
        fseek(f, 0, SEEK_SET);

        fb = new char[sz+1];
        fread(fb, 1, sz, f);
        fclose(f);
        fb[sz] = '\0';
        deb("::loadFileIntoBuf reading file...OK, size: "+GString(sz));
        *size = sz;
        *fileBuf = fb;
        return 0;
    }
    return 1;
}

int postgres::loadFileIntoBuf(GString fileName, char** fileBuf, int *size)
{

    FILE * f;
    //Apparently CR/LF is not counted in fread.
    //Even XML sources should be opened with "rb".
    f = GFile::gFopen(fileName, "rb");
    if( f != NULL )
    {
        char* fb;
        long sz;
        deb("::loadFileIntoBuf reading file....");
        fseek(f, 0, SEEK_END);
        sz = ftell(f);
        fseek(f, 0, SEEK_SET);
        fb = new char[sz+1];
        long res = (long)fread(fb,sizeof(char), sz, f);
        fclose(f);
        deb("::trying to encode....");
        std::string enc = GStuff::base64_encode((unsigned char*) fb, sz);
        deb("::trying to encode....Done.");
        delete [] fb;
        sz = (long)enc.size();
        fb = new char[sz+1];
        strncpy(fb, (char*)GString(enc), sz);
        fb[sz] = '\0';

        *size = sz;
        *fileBuf = fb;
        deb("::loadFileIntoBuf reading file...OK, encoded size: "+GString(*size)+", bytesRead from orig. file: "+GString(res)+", GString(enc): "+GString(GString(enc).length()));

        /*
        FILE * fOut;
        fOut = fopen("/home/moi/develop/c/pmf6/decoded.bin", "ab");
        std::string ret = GStuff::base64_decode((char*) fb);
        fwrite((char*) ret.c_str(),1,ret.size(),fOut);
        fclose(fOut);
        */
        return 0;
    }
    return 1;
}

/*
int postgres::loadFileIntoBuf(GString fileName, char** fileBuf, int *size)
{

    FILE * f;
    //Apparently CR/LF is not counted in fread.
    //Even XML sources should be opened with "rb".
    f = fopen(fileName, "rb");
    if( f != NULL )
    {
        deb("::loadFileIntoBuf reading file....");
        fseek(f, 0, SEEK_END);
        *size = ftell(f);
        fseek(f, 0, SEEK_SET);
        *fileBuf = new char[(*size)+1];
        int res = fread(*fileBuf,sizeof(char),*size, f);
        fclose(f);
        std::string enc = GStuff::base64_encode((unsigned char*) *fileBuf, *size);

        delete [] *fileBuf;
        *fileBuf = new char[enc.size()+1];
        memset(*fileBuf, '0', enc.size());
        memcpy(*fileBuf, GString(enc), enc.size());
        *size = enc.size();
        *fileBuf[*size] = 0;

        printf("BUF: %s\n", *fileBuf);
        deb("::loadFileIntoBuf reading file...OK, encoded size: "+GString(*size)+", bytesRead from orig. file: "+GString(res)+", GString(enc): "+GString(GString(enc).length()));

        return 0;
    }
    return 1;
}
*/

void postgres::impExpLob()
{
    Oid         lobjOid;

    m_pRes = PQexec(m_pgConn, "begin");

    lobjOid = lo_import(m_pgConn, "/home/moi/tok.txt");

    lo_export(m_pgConn, lobjOid, "/home/moi/tok3.txt");

    m_pRes = PQexec(m_pgConn, "end");
}

GString postgres::allPurposeFunction(GKeyVal *pKeyVal, GKeyVal * outFileSeq )
{
    //GString s =  (*pKeyVal)[1]->key;
    if( pKeyVal->hasKey("UNLINK_BLOB"))
    {
        GString oid = pKeyVal->getValForKey("UNLINK_BLOB");
        m_pRes = PQexec(m_pgConn, "begin");
        lo_unlink(m_pgConn, oid.asInt());
        m_pRes = PQexec(m_pgConn, "end");
        return sqlError();
    }
    if( pKeyVal->hasKey("EXPORT_TO_CSV"))
    {
        return exportCsvBytea(pKeyVal);
    }
    else if( pKeyVal->hasKey("EXPORT_TO_OWN"))
    {
        return exportOwnFormat(pKeyVal, outFileSeq);
    }

    return "";
}
/*
GString postgres::importCsvBytea(GString table, GString srcFile, GString logFile, GString delim, int hasHeader, int commitCount, int byteaAsFile)
{
    GFile gf(srcFile);
    GString line;
    if( gf.lines() == 0 ) return "";
    remove(logFile);

    GString cmd, err;
    line = gf.initLineCrs();
    int count = 0;
    int fullCount = 0;
    if( commitCount > 0 ) err = initAll("BEGIN");
    while( 1 )
    {
        line = gf.lineAtCrs();
        fullCount++;
        cmd = createInsertCmd(table, line, delim);
        if( cmd == ERR_COL_NUMBER )
        {
            writeLog("Line #"+GString(fullCount)+" cannot be imported: Wrong number of columns");
            if( !f.nextLineCrs() ) break;
            continue;
        }
        err = m_pDSQL->initAll(cmd);
        if( err.length() ) writeLog("Line #"+GString(fullCount)+" cannot be imported: "+err);
        count++;

        if( count >= commitCount && commitCount > 0 )
        {
            count = 0;
            err = m_pDSQL->initAll("COMMIT");
            err = m_pDSQL->initAll("BEGIN");
        }
        if( !f.nextLineCrs() ) break;
    }
    if( commitCount > 0 ) err = m_pDSQL->initAll("COMMIT");
}

GString postgres::createInsertCmd(GString table, GString line, GString delim)
{
    GString cmd = "INSERT INTO "+table+" VALUES (";
    GSeq <GString> elmts = line.split(delim);
    for(int i = 1; i <= elmts.numberOfElements(); ++i )
    {
        GString data = elmts.elementAtPosition(i)+GString(",");
        if( data )
        cmd += elmts.elementAtPosition(i)+GString(",");
    }
    cmd = cmd.stripTrailing(",") + ")";
    return cmd;
}
*/
void postgres::convertToBin(GString inFile, GString outFile)
{
    char buf[3];
    buf[2] = 0;

    std::string src = (char*)(inFile.stripLeading("\\x"));
    std::stringstream inStream(src);
    inStream.flags(std::ios_base::hex);
    std::ofstream outStream((char*)outFile, std::ios_base::binary | std::ios_base::out);
    int count = 0;
    while (inStream)
    {
        inStream >> buf[0] >> buf[1];
        long val = strtol(buf, nullptr, 16);
        outStream << static_cast<unsigned char>(val & 0xFF);
        count++;
    }

    //int size = sizeof(outStream);
}

GString postgres::exportOwnFormat(GKeyVal *pKeyVal, GKeyVal * )
{
    GString data;
    deb("::exportOwnFormat, start");
    GString message = pKeyVal->getValForKey("SQLCMD");
    GString targetFile = pKeyVal->getValForKey("TARGET_FILE");
    GString targetPath = pKeyVal->getValForKey("TARGET_PATH");
    GString delim = pKeyVal->getValForKey("DELIM");
    GString codePage = pKeyVal->getValForKey("CODEPAGE");

    if( codePage.strip().length() )
    {
        GString err = this->initAll("SET CLIENT_ENCODING TO '"+codePage+"'; ");
        if( err.length() )return err;
    }


    GFile trgFile(targetPath+targetFile, GF_OVERWRITE);
    m_pRes = PQexec(m_pgConn, message);
    if (PQresultStatus(m_pRes) == PGRES_COMMAND_OK) return "";
    else
    {
        sqlError();
        if(m_strLastError.length()) return m_strLastError;
    }
    m_pRes = PQexec(m_pgConn, "BEGIN");
    if (PQresultStatus(m_pRes) != PGRES_COMMAND_OK)
    {
        return sqlError();
    }


    message = "DECLARE myCRS CURSOR FOR "+message;
    m_pRes = PQexec(m_pgConn, message);
    if (PQresultStatus(m_pRes) != PGRES_COMMAND_OK)
    {
        sqlError();
        clearPgRes();
        m_pRes = PQexec(m_pgConn, "END");
        return m_strLastError;
    }

    m_pRes = PQexec(m_pgConn, "FETCH ALL in myCRS");
    if (PQresultStatus(m_pRes) != PGRES_TUPLES_OK)
    {
        GString err = sqlError();
        m_pRes = PQexec(m_pgConn, "CLOSE myCRS");
        m_pRes = PQexec(m_pgConn, "END");
        return err;
    }
    deb("cols: "+GString(m_iNumberOfColumns));

    sqlTypeSeq.removeAll();
    int colCount = PQnfields(m_pRes);
    GString out;
    //Header
    for (int i = 0; i < colCount; i++)
    {
        out += GString(PQfname(m_pRes, i)).strip("\"")+delim;
        sqlTypeSeq.add(PQftype(m_pRes, i));
    }

    //Rows
    trgFile.addLine("PMF_BASE64_Export");
    out = "";
    for (int i = 0; i < PQntuples(m_pRes); i++)
    {
        GString fullRow = "";
        deb("::exportOwnFormat, fetching. --> Row: "+GString(i));
        out = "";
        for (int j = 0; j < colCount; j++)
        {
            deb("::exportByteArrayToFile, fetching. Col: "+GString(j));
            if( isNumType(j+1) ) data = GString(PQgetvalue(m_pRes, i, j)).strip("'");
            else data = "'"+GString(PQgetvalue(m_pRes, i, j))+"'";
            fullRow += GStuff::encryptToBase64(data) + DEF_DELIM;

/*
            if( isNumType(j+1) ) data = PQgetvalue(m_pRes, i, j);
            else if( sqlType(j+1) == BOOL_PMF )
            {
                data = GString(PQgetvalue(m_pRes, i, j)).strip("'");
                data = data == "t" ? "'true'" : "'false'";
            }
            else
            {
                GFile ba_file(targetPath+targetFile+"_PMF_"+GString(i)+"_"+GString(j), GF_OVERWRITE);
                data = "'"+GString(PQgetvalue(m_pRes, i, j))+"'";
                if( PQgetisnull(m_pRes, i, j) )data = "NULL";
                ba_file.addLine(data);
                data = targetFile+"_PMF_"+GString(i)+"_"+GString(j);
            }
            out += data + delim;
*/
        }
        GFile ba_file(targetPath+targetFile+"_PMF_"+GString(i), GF_OVERWRITE);
        ba_file.addLine(fullRow.stripTrailing(DEF_DELIM));

        trgFile.addLine(targetPath+targetFile+"_PMF_"+GString(i));
        /*
        deb("::exportOwnFormat, row "+GString(i)+ " done.");

        out = out.stripTrailing(delim);
        if( linebreak) trgFile.addLineForOS(out);
        else trgFile.addLine(out);
        */
        deb("::exportOwnFormat, row "+GString(i)+ " done, line added to trgFile");
    }
    deb("::exportOwnFormat, rows done.");
    m_pRes = PQexec(m_pgConn, "CLOSE myCRS");
    m_pRes = PQexec(m_pgConn, "END");
    return sqlError();

}

GString postgres::exportCsvBytea(GKeyVal *pKeyVal)
{

    deb("::exportByteArrayToFile, start");
    GString message = pKeyVal->getValForKey("SQLCMD");
    GString targetFile = pKeyVal->getValForKey("TARGET_FILE");
    GString targetPath = pKeyVal->getValForKey("TARGET_PATH");
    GString delim = pKeyVal->getValForKey("DELIM");
    GString codePage = pKeyVal->getValForKey("CODEPAGE");
    int writeHeader = pKeyVal->getValForKey("WRITE_HEADER").asInt();
    int byteaAsFile = pKeyVal->getValForKey("BYTEA_AS_FILE").asInt();
    int xmlAsFile = pKeyVal->getValForKey("XML_AS_FILE").asInt();
    int textAsFile = pKeyVal->getValForKey("TEXT_AS_FILE").asInt();
    int exportLobs = pKeyVal->getValForKey("EXPORT_LOBS").asInt();
    int linebreak = pKeyVal->getValForKey("LINEBREAK").asInt();

    if( codePage.strip().length() )
    {
        GString err = this->initAll("SET CLIENT_ENCODING TO '"+codePage+"'; ");
        if( err.length() )return err;
    }


    GFile trgFile(targetPath+"/"+targetFile, GF_OVERWRITE);
    m_pRes = PQexec(m_pgConn, message);
    if (PQresultStatus(m_pRes) == PGRES_COMMAND_OK) return "";
    else
    {
        sqlError();
        if(m_strLastError.length()) return m_strLastError;
    }
    m_pRes = PQexec(m_pgConn, "BEGIN");
    if (PQresultStatus(m_pRes) != PGRES_COMMAND_OK)
    {
        return sqlError();
    }


    message = "DECLARE myCRS CURSOR FOR "+message;
    m_pRes = PQexec(m_pgConn, message);
    if (PQresultStatus(m_pRes) != PGRES_COMMAND_OK)
    {
        sqlError();
        clearPgRes();
        m_pRes = PQexec(m_pgConn, "END");
        return m_strLastError;
    }

    m_pRes = PQexec(m_pgConn, "FETCH ALL in myCRS");
    if (PQresultStatus(m_pRes) != PGRES_TUPLES_OK)
    {
        GString err = sqlError();
        m_pRes = PQexec(m_pgConn, "CLOSE myCRS");
        m_pRes = PQexec(m_pgConn, "END");
        return err;
    }
    deb("cols: "+GString(m_iNumberOfColumns));

    sqlTypeSeq.removeAll();
    int colCount = PQnfields(m_pRes);
    GString out;
    //Header
    for (int i = 0; i < colCount; i++)
    {
        out += GString(PQfname(m_pRes, i)).strip("\"")+delim;
        sqlTypeSeq.add(PQftype(m_pRes, i));
    }
    out = out.stripTrailing(delim);
    if( writeHeader )
    {
        if( linebreak) trgFile.addLineForOS(out);
        else trgFile.addLine(out);
    }

    //Rows
    GString data;

    for (int i = 0; i < PQntuples(m_pRes); i++)
    {
        out = "";
        for (int j = 0; j < colCount; j++)
        {

            deb("::exportByteArrayToFile, fetching. Col: "+GString(j));
            data = GString(PQgetvalue(m_pRes, i, j)).strip("'");

            if( PQgetisnull(m_pRes, i, j) )data = "NULL";
            else if( isNumType(j+1) ) data = PQgetvalue(m_pRes, i, j);
            else if ( isXMLCol(j+1) && xmlAsFile == 0 )
            {
                deb("::exportByteArrayToFile, fetching. Col: "+GString(j)+ " is XML");
                data = "'"+GString(PQgetvalue(m_pRes, i, j)).removeAll('\n')+"'";
                deb("::exportByteArrayToFile, fetching. Col: "+GString(j)+ " is XML, data fetched");
            }
            else if( simpleColType(j+1) == CT_PMF_TXT && textAsFile )
            {
                GFile ba_file(targetPath+targetFile+"_PMF_"+GString(i)+"_"+GString(j), GF_OVERWRITE);
                data = "'"+GString(PQgetvalue(m_pRes, i, j))+"'";
                ba_file.addLine(data);
                data = targetFile+"_PMF_"+GString(i)+"_"+GString(j);
            }
            else if( isXMLCol(j+1) && xmlAsFile )
            {
                GFile ba_file(targetPath+targetFile+"_PMF_"+GString(i)+"_"+GString(j), GF_OVERWRITE);
                data = "'"+GString(PQgetvalue(m_pRes, i, j))+"'";
                ba_file.addLine(data);
                data = targetFile+"_PMF_"+GString(i)+"_"+GString(j);
            }
            else if( (isLOBCol(j+1) || simpleColType(j+1) == CT_CLOB) && byteaAsFile && exportLobs )
            {
                //GStuff::writeHexToBinFile("'"+GString(PQgetvalue(m_pRes, i, j))+"'", targetFile+"_PMF_"+GString(i)+"_"+GString(j));
                //data = targetFile+"_PMF_"+GString(i)+"_"+GString(j);
                GFile ba_file(targetPath+targetFile+"_PMF_"+GString(i)+"_"+GString(j), GF_OVERWRITE);
                data = "'"+GString(PQgetvalue(m_pRes, i, j))+"'";
                deb("write out data: "+data+"<--");
                ba_file.addLine(data);
                data = targetFile+"_PMF_"+GString(i)+"_"+GString(j);
            }
            else if( sqlType(j+1) == BOOL_PMF )
            {
                data = GString(PQgetvalue(m_pRes, i, j)).strip("'");
                data = data == "t" ? "'true'" : "'false'";
            }
            else if( (isLOBCol(j+1) || simpleColType(j+1) == CT_CLOB) && !exportLobs ) data ="NULL";
            else data = "'"+GString(PQgetvalue(m_pRes, i, j))+"'";
#ifndef UTF8_IN_GUI
            //            data = data.fromUtf8();
#endif
            out += data + delim;
        }
        deb("::exportByteArrayToFile, row "+GString(i)+ " done.");
        out = out.stripTrailing(delim);
        if( linebreak) trgFile.addLineForOS(out);
        else trgFile.addLine(out);
        deb("::exportByteArrayToFile, row "+GString(i)+ " done, line added to trgFile");

    }
    deb("::exportByteArrayToFile, rows done.");
    m_pRes = PQexec(m_pgConn, "CLOSE myCRS");
    m_pRes = PQexec(m_pgConn, "END");

    return sqlError();
}

GString postgres::exportBlob(unsigned int oid, GString target)
{
    m_pRes = PQexec(m_pgConn, "begin");
    int erc = lo_export(m_pgConn, oid, target);
    m_pRes = PQexec(m_pgConn, "end");
    if( erc == 1 ) return "";
    return sqlError();
}

long postgres::importBlob(GSeq <GString> *fileSeq)
{
    if( fileSeq->numberOfElements() == 0 ) return -1;
    Oid         lobjOid;
    m_pRes = PQexec(m_pgConn, "begin");
    lobjOid = lo_import(m_pgConn, fileSeq->elementAtPosition(1));
    m_pRes = PQexec(m_pgConn, "end");
    return lobjOid;
}

long postgres::uploadBlob(GString cmd, GSeq <GString> *fileSeq, GSeq <long> *lobType)
{
    deb("::uploadBlob, cmd: "+cmd);

    if( lobType->elementAtPosition(1) == PSTGRS_LOB)
    {
        return importBlob(fileSeq);
    }

    const char   *const *fileBuf = new char* [fileSeq->numberOfElements()];
    int  *const fileSize = new int[fileSeq->numberOfElements()];

    int rc = 0;
    for( unsigned long i = 1; i <= fileSeq->numberOfElements(); ++i )
    {
        int pos = cmd.indexOf("?");
        cmd = cmd.replaceAt(pos, " ");

        if( lobType->elementAtPosition(i) == PSTGRS_BYTEA )
        {
            //if( sqlType(colName) == PSTGRS_BYTEA ) cmd = cmd.change(colName, "encode("+colName+",'escape')");
            rc += loadFileIntoBuf(fileSeq->elementAtPosition(i),  (char**) &(fileBuf[i-1]), &(fileSize[i-1]));
            cmd = cmd.insert("decode($"+GString(i)+", 'base64')", pos);
        }
        else
        {
            rc += loadFileIntoBufNoConvert(fileSeq->elementAtPosition(i),  (char**) &(fileBuf[i-1]), &(fileSize[i-1]));
            cmd = cmd.insert("$"+GString(i)+"::XML", pos);
        }
    }
//    if( rc )
//    {
//        delete [] fileBuf;
//        delete [] fileSize;
//        m_iLastSqlCode = 1;
//        return 1;
//    }
    m_pRes = PQexecParams(m_pgConn, cmd, fileSeq->numberOfElements(), NULL, fileBuf, fileSize, NULL, 0);
    GString s = PQresultStatus(m_pRes);
    for( unsigned long i = 0; i < fileSeq->numberOfElements(); ++i )
    {
        if(!rc) delete [] fileBuf[i];
    }

    delete [] fileBuf;
    delete [] fileSize;

    if (PQresultStatus(m_pRes) != PGRES_COMMAND_OK)
    {
        return -1;
    }
    m_iLastSqlCode = 0;
    return 0;
}

GString postgres::descriptorToFile( GString cmd, GString &blobFile, long * outSize )
{
    deb("::descriptorToFile, cmd: "+cmd);
    if(cmd.subString(1, 10) == "SAVEPGSQL ")
    {
        GSeq <GString> list = cmd.split(' ');
        int oid = list.elementAtPosition(2).asInt();
        return exportBlob(oid, blobFile);
    }
    *outSize = 0;
    postgres ps(*this);
    GSeq<GString> cmdSeq = cmd.split(' ');
    if( cmdSeq.numberOfElements() < 2) return "Invalid sqlCmd: "+cmd;

    GString colName = cleanString(cmdSeq.elementAtPosition(2));
    if( colName == "*" ) return "Invalid column";

    //1. translate colName
    GString encCol = colName;
    if( sqlType(colName) == PSTGRS_BYTEA ) encCol = "translate(encode("+colName+",'base64'), E'\n', '')";
    if( sqlType(colName) == PSTGRS_XML )   encCol = "cast("+colName+" as text)";
    //if( sqlType(colName) == TEXT_PMF )   encCol = "cast("+colName+" as text)";
    cmdSeq.replaceAt(2, encCol);
    //2. rebuild cmd
    cmd = "";
    for(unsigned long i = 1; i <= cmdSeq.numberOfElements(); ++i)
    {
        cmd += cmdSeq.elementAtPosition(i)+" ";
    }


    /* Not good: If table is "DATA.XYZ" and colName is "DATA", the below 'change' fails:
    if( sqlType(colName) == PSTGRS_BYTEA ) cmd = cmd.change(colName, "translate(encode("+colName+",'base64'), E'\n', '')");
    //if( sqlType(colName) == PSTGRS_BYTEA ) cmd = cmd.change(colName, "translate(encode("+colName+",'hex'), E'\n', '')");
    if( sqlType(colName) == PSTGRS_XML ) cmd = cmd.change(colName, "cast("+colName+" as text)");

    //if( sqlType(colName) == PSTGRS_BYTEA ) cmd = cmd.change(colName, "encode("+colName+",'hex')");
    //if( sqlType(colName) == PSTGRS_BYTEA ) cmd = cmd.change(colName, "encode("+colName+",'escape')");
    */

    deb("::descriptorToFile: translated cmd: "+cmd);
    ps.setCLOBReader(1);
    //GString err = ps.initAllInternal(cmd, -1, 0, 1);
    GString err = ps.initAllCrs(cmd, -1, 0);


    ps.setCLOBReader(0);
    if( ps.numberOfColumns() > 1 ) return "Invalid result (colCount > 1) for  '"+cmd+"'";
    if( err.length() ) return err;
    if( ps.numberOfRows() == 0 ) return "Apparently table contents have changed.";

    GString raw = ps.rowElement(1,1).strip("'");

//    This failes with really big bytea
//    if( sqlType(colName) == PSTGRS_BYTEA )
//    {
//        GStuff::writeHexToBinFile(raw, blobFile);
//    }
//    else
//    {
//        FILE * f;
//        f = fopen(blobFile, "wb");
//        *outSize = fwrite((char*) raw, 1, raw.length(), f);
//        fclose(f);
//    }
    //If data was fetched as base64, use this:
    FILE * f;
    f = GFile::gFopen(blobFile, "wb");
    deb("::descriptorToFile: col: "+colName+", sqltype: "+GString(sqlType(colName))+", dataFile: "+blobFile);
    if( sqlType(colName) == PSTGRS_BYTEA )
    {
        deb("::descriptorToFile: have BYTEA");
        std::string ret = GStuff::base64_decode((char*) raw);
        *outSize = (int)fwrite((char*) ret.c_str(),1,ret.size(),f);
    }
    else *outSize = (int)fwrite((char*) raw, 1, raw.length(), f);
    fclose(f);
    err = sqlError();
    if( err.occurrencesOf("22p05") && *outSize > 0 ) return "";
    return sqlError();
}

int postgres::writeToFile(GString fileName, GString data, int len)
{
    FILE * f;
    f = GFile::gFopen(fileName, "ab");
    int written = (int)fwrite((char*) data,1,len,f);
    fclose(f);
    return written;
}

signed long postgres::getCost()
{
    return -1;
}

int postgres::simpleColType(int i)
{
    if( i < 1 || (unsigned long)i > sqlTypeSeq.numberOfElements() ) return CT_UNKNOWN;

    if(isXMLCol(i)) return CT_XML;
    if(sqlType(i) == PSTGRS_BYTEA) return CT_BLOB;
    //if( sqlType(i) == TEXT_PMF ) return CT_CLOB;
    if( sqlType(i) == TEXT_PMF ) return CT_PMF_TXT;

    if(isNumType(i)) return CT_INTEGER;
    if(isDateTime(i)) return CT_DATE;
    return CT_STRING;
}

int postgres::isLOBCol(int i)
{
    if( i < 1 || (unsigned long)i > sqlTypeSeq.numberOfElements() ) return 0;
    switch(sqlTypeSeq.elementAtPosition(i))
    {
        case PSTGRS_BYTEA:
        //case TEXT_PMF:
            return 1;
    }
    return 0;
}

int postgres::isNullable(int i)
{
    if( i < 1 || (unsigned long)i > sqlIndVarSeq.numberOfElements() ) return 1;
    return sqlIndVarSeq.elementAtPosition(i);
}


int postgres::isFixedChar(int i)
{
    if( i < 1 || (unsigned long)i > sqlTypeSeq.numberOfElements() ) return 0;
    return 0;
}

int postgres::getDataBases(GSeq <CON_SET*> *dbList)
{
    GString err = this->initAll("SELECT datname FROM pg_database order by datname");
    if( err.length() )
    {
        deb("getDataBases, error: "+err);
        return 0;
    }
    CON_SET * pCS;
    for( unsigned long i = 1; i <= this->numberOfRows(); ++i )
    {
        pCS = new CON_SET;
        pCS->init();
        pCS->DB = this->rowElement(i, 1);
        deb("getDataBases, got "+pCS->DB);
        pCS->Host = m_strHost;
        pCS->Type = _POSTGRES;
        pCS->Port = m_strPort;
        pCS->UID = m_strUID;
        pCS->PWD = m_strPWD;
        pCS->CltEnc = "";
        dbList->add(pCS);
    }
    deb("getDataBases done");
    return 0;
}


void postgres::setCurrentDatabase(GString db)
{
    m_strCurrentDatabase = db;
    //this->initAll("use "+m_strCurrentDatabase);
}
GString postgres::currentDatabase()
{
    return m_strCurrentDatabase;
}

/*****************************************************************************
*
* PRIVATE METHOD
*
*****************************************************************************/
void postgres::resetAllSeq()
{
    GRowHdl * aLine;
    hostVarSeq.removeAll();
    sqlTypeSeq.removeAll();
    sqlVarLengthSeq.removeAll();
    sqlIndVarSeq.removeAll();
    sqlForBitSeq.removeAll();
    sqlBitSeq.removeAll();
    sqlLenSeq.removeAll();
    simpleColTypeSeq.removeAll();
    m_iNumberOfRows   = 0;
    m_iNumberOfColumns = 0;

    while( !allRowsSeq.isEmpty() )
    {
      aLine = allRowsSeq.firstElement();
      //aLine->deleteLine();
      delete aLine;
      allRowsSeq.removeFirst();
    }
}

int postgres::getColSpecs(GString table, GSeq<COL_SPEC*> *specSeq)
{

    GString tabSchema = this->tabSchema(table);
    GString tabName   = this->tabName(table);
    COL_SPEC *cSpec;

    postgres tmpSql(*this);

    //pre-check for constraints for any column in this table. Saves time later/below
    GString cmd = "SELECT * FROM information_schema.constraint_column_usage WHERE table_name='"+tabName+"' AND "
           "table_schema='"+tabSchema+"' AND table_catalog='"+m_strCurrentDatabase+"'";
    tmpSql.initAll(cmd);
    int tableHasConstraints = tmpSql.numberOfRows();

    tmpSql.initAll("select * from "+table, 0);

    this->setCLOBReader(1); //This will read any CLOB into fieldData

    cmd = "SELECT column_name, data_type, character_maximum_length, numeric_precision, numeric_scale, is_nullable, column_default, is_identity, "
                  "identity_generation, identity_start, identity_increment, identity_maximum, identity_minimum, identity_cycle, is_updatable "
                  "FROM information_schema.COLUMNS WHERE TABLE_SCHEMA='"+tabSchema+"' AND table_name='"+tabName+"'";
    deb("::getColSpecs: "+cmd);

    this->initAll(cmd);



    //printf("Table: %s\n", (char*) table);
    for( unsigned i=1; i<=this->numberOfRows(); ++i )
    {
        cSpec = new COL_SPEC;
        cSpec->init();

        cSpec->ColName = this->rowElement(i,1).strip("'");
        cSpec->ColType = tmpSql.sqlType(cSpec->ColName);
        //printf(" colName: %s, colTpe: %i\n", (char*) cSpec->ColName, cSpec->ColType);

        /* colType CHARACTER (from syscat.tables) needs to be truncated to CHAR */
        cSpec->ColTypeName = this->rowElement(i,2).strip("'");
        if( cSpec->ColTypeName == "CHARACTER" ) cSpec->ColTypeName = "CHAR";


        /* SMALLINT, INTEGER, BIGINT, DOUBLE */
        if( cSpec->ColTypeName.occurrencesOf("int") > 0 ||
                cSpec->ColTypeName.occurrencesOf("double") > 0 ||
                cSpec->ColTypeName.occurrencesOf("float") > 0 ||
                cSpec->ColTypeName.occurrencesOf("date") > 0 ||
                cSpec->ColTypeName.occurrencesOf("serial") > 0 ||
                cSpec->ColTypeName.occurrencesOf("box") > 0 ||
                cSpec->ColTypeName.occurrencesOf("boolean") > 0 ||
                cSpec->ColTypeName.occurrencesOf("json") > 0 ||
                cSpec->ColTypeName.occurrencesOf("line") > 0 ||
                cSpec->ColTypeName.occurrencesOf("time"))
        {
            cSpec->Length = "N/A";
        }
        /* DECIMAL: (LENGTH, SCALE) */
        else if( cSpec->ColTypeName.occurrencesOf("decimal") || cSpec->ColTypeName.occurrencesOf("numeric") )
        {
            cSpec->Length = this->rowElement(i,4)+", "+this->rowElement(i,5);
        }
        else if( cSpec->ColTypeName.occurrencesOf("xml") || cSpec->ColTypeName.occurrencesOf("bytea") )
        {
            cSpec->Length = "N/A";
        }
        else
        {
            cSpec->Length = this->rowElement(i,3).strip("'");
        }
        /* check for NOT NULL, DEFAULT */
        if( this->rowElement(i,6) == "'NO'" )
        {
            cSpec->Nullable = "NOT NULL";
        }
        //if( !this->isNull(i, 7) )
        if( this->rowElement(i,7) != "NULL" )
        {
            cSpec->Default = this->rowElement(i,7);
            GString tmp = cSpec->Default;
            if( tmp.lowerCase().removeAll(' ') == "'now()'" ) cSpec->Default = cleanString(cSpec->Default);
            else if( tmp.upperCase() == "'CURRENT_TIMESTAMP'" ) cSpec->Default = cleanString(cSpec->Default);
        }
        if( this->rowElement(i, 8) == "'YES'" )
        {
            cSpec->Identity = "Y";
            cSpec->Misc = "GENERATED "+this->rowElement(i, 9).strip("\'")+" AS IDENTITY (START WITH "+this->rowElement(i, 10).strip("\'")+" INCREMENT BY "+this->rowElement(i, 11).strip("\'")+")";
            //cSpec->Default = "";
        }
        //Check constraints for each column
        if( tableHasConstraints ) cSpec->Misc += getConstraintForCol(tabSchema, tabName, cSpec->ColName);


        specSeq->add(cSpec);

    }

    this->setCLOBReader(0);
    return 0;
}

GString postgres::getConstraintForCol(GString schema, GString tableName, GString col)
{
    postgres * tmp = new postgres(*this);
    GString cmd = "SELECT * FROM information_schema.constraint_column_usage WHERE table_name='"+tableName+"' AND "
           "table_schema='"+schema+"' AND table_catalog='"+m_strCurrentDatabase+"' AND "
           "column_name='"+col+"'";
    tmp->initAll(cmd);
    if( tmp->numberOfRows() == 0 )
    {
        delete tmp;
        return "";
    }

    cmd = "SELECT usg.constraint_name, check_clause FROM information_schema.columns cols "
        "join information_schema.constraint_column_usage usg on "
        "usg.table_name='"+tableName+"' AND usg.column_name=cols.column_name and cols.table_schema=usg.table_schema "
        "join information_schema.check_constraints cstrt on  usg.constraint_name=cstrt.constraint_name and cstrt.constraint_schema=usg.table_schema "
        "and cols.table_catalog=usg.table_catalog and usg.table_catalog=cstrt.constraint_catalog "
        " WHERE cols.table_name=usg.table_name and cols.table_schema='"+schema+"' and cols.table_catalog='"+m_strCurrentDatabase+"' "
        " and cols.column_name='"+col+"' and usg.column_name=cols.column_name";
    tmp->initAll(cmd);


    GString ret;
    if( tmp->numberOfRows() > 0 ) ret = "CONSTRAINT \""+tmp->rowElement(1, 1).strip("\'")+"\" CHECK ("+tmp->rowElement(1, 2).strip("\'")+")";


    delete tmp;
    printf("CONSTR CMD: %s\nRET: %s\n", (char*) cmd, (char*) ret);
    return ret;
}


int postgres::getIdentityColParams(GString table, int *seed, int * incr)
{
    postgres * tmp = new postgres(*this);
    tmp->initAll("select IDENT_SEED ( '"+table+"' )");
    *seed = tmp->rowElement(1,1).asInt();

    tmp->initAll("select IDENT_INCR ( '"+table+"' )");
    *incr = tmp->rowElement(1,1).asInt();

    delete tmp  ;
    return 0;
}


int postgres::getTriggers(GString table, GString *text)
{

    *text = "-- Triggers and routines --";
    GSeq <GString> trgSeq = getTriggerSeq(table);
    for(unsigned long i = 1; i <= trgSeq.numberOfElements(); ++i)
    {
        *text += "\n-- Entry #"+GString(i)+":\n"+trgSeq.elementAtPosition(i);
    }
    return 0;
}

GSeq <GString> postgres::getTriggerSeq(GString table)
{
    deb("getTriggerSeq start");
    GString tabSchema = this->tabSchema(table);
    GString tabName   = this->tabName(table);
    GString trig;

    GString routineName, routine, routineString;
    GSeq <GString> triggerSeq;

    this->setCLOBReader(1); //This will read any CLOB into fieldData

    GString cmd = "select trigger_schema, trigger_name, action_timing, event_manipulation, action_statement, trigger_catalog "
            "from information_schema.triggers where event_object_schema='"+tabSchema+"' and event_object_table='"+tabName+"' order by action_order";
    this->initAll(cmd);


    for( unsigned long i = 1; i <= this->numberOfRows(); ++i )
    {
        routineName = rowElement(i, 5).strip("'");
        if( routineName.occurrencesOf("EXECUTE FUNCTION "))
        {
            routineName = routineName.stripLeading("EXECUTE FUNCTION ");
            routine = getRoutineDefinition(rowElement(i, 6).strip("'"), routineName);
            routineString = "CREATE OR REPLACE FUNCTION "+routineName+" RETURNS TRIGGER AS $$ \n"
                    "   BEGIN \n"
                    "      "+routine+"\n$$ LANGUAGE PLPGSQL;";
            if( !triggerSeq.contains(routineString) )triggerSeq.add(routineString);
        }

        trig = "CREATE OR REPLACE TRIGGER "+this->rowElement(i, 2).strip("'")+" "+this->rowElement(i, 3).strip("'")+" "+this->rowElement(i, 4).strip("'");
        trig += getTriggerColumns(tabSchema, tabName, this->rowElement(i, 2).strip("'"));
        trig += " ON "+table+" FOR EACH ROW "+this->rowElement(i, 5).strip("'")+";";
        triggerSeq.add(trig);
    }
    this->setCLOBReader(0);
    return triggerSeq;
}

GString postgres::getRoutineDefinition(GString catalog, GString routineName)
{

    GString routineDefinition;
    if( routineName.occurrencesOf("(") == 0 ) return "";
    routineName = routineName.subString(1, routineName.indexOf("(")-1);
    postgres * tmp = new postgres(*this);
    GString cmd = "select routine_definition from information_schema.routines where "
            "routine_name='"+routineName+"' and routine_catalog='"+catalog+"'";
    tmp->initAll(cmd);
    if( tmp->numberOfRows() > 0 )
    {
        routineDefinition = tmp->rowElement(1, 1).strip("'");
    }
    delete tmp;
    return routineDefinition;
}

GString postgres::getTriggerColumns(GString tabSchema, GString tabName, GString triggerName)
{
    postgres * tmp = new postgres(*this);
    GString cmd = "select event_object_column from information_schema.triggered_update_columns where "
            "event_object_schema='"+tabSchema+"' and event_object_table='"+tabName+"' "
            "and trigger_name='"+triggerName+"'";
    tmp->initAll(cmd);
    if( tmp->numberOfRows() == 0 ) return "";
    GString colNames = " OF ";
    for( unsigned long i = 1; i <= tmp->numberOfRows(); ++i )
    {
        colNames += "\""+tmp->rowElement(i, 1).strip("'")+"\", ";
    }
    delete tmp;
    return colNames.stripTrailing(", ")+"\n";
}



GSeq <IDX_INFO*> postgres::getIndexeInfo(GString table)
{
    GSeq <IDX_INFO*> indexSeq;
    GString cmd = "SELECT contype, connamespace::regnamespace, conrelid::regclass, attname, conname, indexdef "
          "FROM pg_attribute a JOIN pg_constraint c ON attrelid = conrelid AND attnum = ANY (conkey) "
          "JOIN pg_catalog.pg_indexes i on schemaname='"+table+"' and tablename='"+tabName(table)+"' "
          "and indexname=c.conname "
          "where connamespace='"+table+"'::regnamespace and conrelid ='"+table+"."+tabName(table)+"'::regclass "
          //"where connamespace='"+tabSchema(table)+"'::regnamespace and conrelid ='"+tabName(table)+"'::regclass "
          "and contype != 'f' "
          "order by c.contype, c.conname";

//    cmd ="select *,idx.relname as index_name, insp.nspname as index_schema, tbl.relname as table_name, tnsp.nspname as table_schema,"
//         "pgi.indisunique,pgi.indisprimaryfrom pg_index pgi"
//         "join pg_class idx on idx.oid = pgi.indexrelid  join pg_namespace insp on insp.oid = idx.relnamespace "
//         "join pg_class tbl on tbl.oid = pgi.indrelid  join pg_namespace tnsp on tnsp.oid = tbl.relnamespace  where "
//         "tnsp.nspname = '"+tabSchema(table)+"' and tbl.relname ='"+tabName(table)+"'";


    cmd = "SELECT idx.indrelid, i.relname, idx.indisunique, idx.indisprimary, am.amname AS index_type, idx.indkey, "
           "ARRAY(SELECT pg_get_indexdef(idx.indexrelid, k + 1, TRUE) FROM generate_subscripts(idx.indkey, 1) AS k ORDER BY k) AS index_keys, "
           "FROM pg_index AS idx JOIN pg_class AS i ON i.oid = idx.indexrelid JOIN pg_am AS am ON i.relam = am.oid JOIN pg_namespace AS NS ON i.relnamespace = NS.OID "
           " JOIN pg_user AS U ON i.relowner = U.usesysid where idx.indrelid  ='"+tabSchema(table)+"."+tabName(table)+"'::regclass ";

    cmd ="SELECT idx.indrelid, relnamespace::regnamespace, i.relname, idx.indisunique, idx.indisprimary, am.amname AS index_type, idx.indkey, ixs.indexdef, "
               "ARRAY(SELECT pg_get_indexdef(idx.indexrelid, k + 1, TRUE) FROM generate_subscripts(idx.indkey, 1) AS k ORDER BY k) AS index_keys "
               "FROM pg_index AS idx JOIN pg_class AS i ON i.oid = idx.indexrelid JOIN pg_am AS am ON i.relam = am.oid JOIN pg_namespace AS NS ON i.relnamespace = NS.OID "
               "join pg_indexes ixs on i.relname=indexname "
			   //"JOIN pg_user AS U ON i.relowner = U.usesysid "
			   "where idx.indrelid ='\""+tabSchema(table)+"\".\""+tabName(table)+"\"'::regclass ";

	deb("Calling getIndexInfoExtended");
    getIndexInfoExtended(cmd, &indexSeq, table);
	deb("Calling getIndexInfoExtended done");

    //foreign keys
//    cmd = "SELECT conrelid::regclass AS table_from, conname, pg_get_constraintdef(oid) FROM   pg_constraint "
//          "WHERE  contype IN ('f') AND    connamespace = '"+tabSchema(table)+"'::regnamespace "
//          "ORDER  BY conrelid::regclass::text, contype DESC;";
//    getIndexInfo(cmd, &indexSeq);

    //This should get all foreign and primary keys
	deb("Calling getIndexInfo, table: "+table);
    cmd = "SELECT contype,'\""+tabSchema(table)+"\"'::regnamespace, conrelid::regclass AS table_from, 'N/A',conname, pg_get_constraintdef(oid) FROM   pg_constraint "
          "WHERE  contype IN ('f') AND connamespace = '\""+tabSchema(table)+"\"'::regnamespace "
          "and (conrelid::regclass::text = '"+table+"' OR conrelid::regclass::text = '\""+tabName(table)+"\"') "
          "ORDER  BY conrelid::regclass::text, contype DESC";

    getIndexInfo(cmd, &indexSeq, table);
	deb("Calling getIndexInfo, table: "+table+" done");

/*
    cmd = "SELECT contype,connamespace::regnamespace, conrelid::regclass, attname, conname, pg_get_constraintdef(c.oid) as cmd "
           "FROM pg_attribute a JOIN pg_constraint c ON attrelid = conrelid AND attnum = ANY (conkey) "
           "where connamespace='"+tabSchema(table)+"'::regnamespace and conrelid ='"+table+"'::regclass "
           //"and contype = 'f' "
           "order by c.contype, c.conname";
    getIndexInfo(cmd, &indexSeq);
*/

    //This should get all remaining indexes
    deb("Calling getIndexInfo for remaining info");
    cmd = "select 's', '"+tabSchema(table)+"', '', 'N/A', indexname, indexdef from pg_catalog.pg_indexes where schemaname='"+tabSchema(table)+"' and tablename='"+tabName(table)+"'";
    getIndexInfo(cmd, &indexSeq, table);
    deb("Calling getIndexInfo for remaining info done");

/*
    cmd = "select contype, schemaname, tablename, indexname, indexdef from pg_catalog.pg_indexes i "
          "full outer join pg_constraint c on conname=indexname where schemaname='"+tabSchema(table)+"' and "
          "tablename='"+tabName(table,1)+"'";
    getIndexInfo(cmd, &indexSeq);
*/
    return indexSeq;

}

void postgres::getIndexInfo(GString cmd, GSeq <IDX_INFO*> *indexSeq, GString tableName)
{
    setCLOBReader(1);
    //GString err = this->initAllInternal(cmd, -1, 0, 1);
    GString err = this->initAllCrs(cmd, -1, 0);
    setCLOBReader(0);

    deb("::getIndexInfo, cmd: "+cmd);
    deb("::getIndexeInfo, err: "+err);
    deb("::getIndexInfo, found: "+GString(this->numberOfRows()));

    GString indName = "";
    IDX_INFO * pIdx;
    for(int  i=1; i<=(int)this->numberOfRows(); ++i )
    {
        if( this->rowElement(i, 5).strip("'") == indName )
        {
            pIdx = indexSeq->lastElement();
            pIdx->Columns += ", "+this->rowElement(i, 4).strip("'");
            continue;
        }
        pIdx = new IDX_INFO;
        pIdx->Iidx = GString(i);
        pIdx->Schema = this->rowElement(i, 2).strip("'").strip('\"');
        pIdx->Name = this->rowElement(i, 5).strip("'");
        if( this->rowElement(i, 1).strip("'") == "p") pIdx->Type = DEF_IDX_PRIM;
        else if( this->rowElement(i, 1).strip("'") == "f") pIdx->Type = DEF_IDX_FORKEY;
        else if( this->rowElement(i, 1).strip("'") == "u") pIdx->Type = DEF_IDX_UNQ;
        else pIdx->Type = DEF_IDX_DUPL;
        if( this->rowElement(i, 4).strip("'") == "N/A")
        {
            pIdx->Columns = getColumnsFromCreateStmt(this->rowElement(i, 6).strip("'"));
        }
        else pIdx->Columns = this->rowElement(i, 4).strip("'");
        pIdx->CreateTime = "N/A";
        pIdx->StatsTime = "N/A";
        pIdx->IsDisabled = "N/A";
        pIdx->DeleteRule = "N/A";
        pIdx->StatsTime = "N/A";
        if( pIdx->Type == DEF_IDX_FORKEY ) pIdx->Stmt = "ALTER TABLE "+tableName+ " ADD CONSTRAINT "+this->rowElement(i, 5).strip("'")+" "+this->rowElement(i, 6).strip("'")+";";
        else pIdx->Stmt = this->rowElement(i, 6).strip("'")+";";        
        indName = this->rowElement(i, 5).strip("'");

        addToIdxSeq(indexSeq, pIdx);
        deb("::getIndexInfo, i: "+GString(i)+", currIDx: "+GString(i)+", Name: "+pIdx->Name+", Type: "+pIdx->Type);
    }
    //Doing this outside the loop saves a (short lived) connection instance
    for( int i = 1; i <= (int)indexSeq->numberOfElements(); ++i )
    {
        getConstraintStmt(indexSeq->elementAtPosition(i), tableName);
    }
}

void postgres::getConstraintStmt(IDX_INFO * pIdx, GString table)
{
    GString cmd = "SELECT column_name FROM information_schema.key_column_usage WHERE constraint_name='"+pIdx->Name+"' "
                  "AND table_schema='"+tabSchema(table)+"' and table_name='"+tabName(table)+"' order by ordinal_position";
    GString err = this->initAllCrs(cmd, -1, 0);
    if( this->numberOfRows() == 0 || err.length() ) return;

    GString cols;
    for(int  i=1; i<=(int)this->numberOfRows(); ++i )
    {
        cols += "\""+this->rowElement(i,1).strip('\'')+"\", ";
    }
    cols = cols.stripTrailing(", ");

    GString stmt;
    if( pIdx->Type == DEF_IDX_UNQ) stmt = "alter table "+table+" add constraint "+pIdx->Name+" unique ("+cols+");";
    else if( pIdx->Type == DEF_IDX_FORKEY || pIdx->Type == DEF_IDX_PRIM )
    {
        GString refStmt = getForeigneKeyStatement(table, pIdx->Name);
        if( refStmt.length() ) stmt = "alter table "+table+" add constraint "+pIdx->Name+" "+refStmt+";";
    }
    else return;

    pIdx->Stmt = stmt;
}


GString postgres::getForeigneKeyStatement(GString table, GString idxName)
{
    GString cmd = " SELECT conname, pg_catalog.pg_get_constraintdef(r.oid, true) as condef "
    "FROM pg_catalog.pg_constraint r WHERE r.conrelid = '"+table+"'::regclass AND (r.contype = 'f' OR r.contype = 'p' ) "
    "AND conname='"+idxName+"'";
    this->initAllCrs(cmd, -1, 0);
    if( !this->numberOfRows() ) return "";
    return this->rowElement(1,2).strip("'");
}

void postgres::getIndexInfoExtended(GString cmd, GSeq <IDX_INFO*> *indexSeq, GString tableName)
{
    setCLOBReader(1);
    GString err = this->initAllCrs(cmd, -1, 0);
    setCLOBReader(0);
    deb("::getIndexInfoExtended, cmd: "+cmd);
    deb("::getIndexInfoExtended, err: "+err);
    deb("::getIndexInfoExtended, found: "+GString(this->numberOfRows()));

    GString indName = "";
    IDX_INFO * pIdx;
    for(int  i=1; i<=(int)this->numberOfRows(); ++i )
    {
        if( this->rowElement(i, 5).strip("'") == indName )
        {
            pIdx = indexSeq->lastElement();
            pIdx->Columns += ", "+this->rowElement(i, 4).strip("'");
            continue;
        }
        pIdx = new IDX_INFO;
        pIdx->Iidx = GString(i);
        pIdx->Schema = this->rowElement(i, 2).strip("'").strip('\"');
        pIdx->Name = this->rowElement(i, 3).strip("'");

        GString col5 = this->rowElement(i, 5).strip("'");
        GString col4 = this->rowElement(i, 4).strip("'");

        if( this->rowElement(i, 5).strip("'") == GString("true") || this->rowElement(i, 5).strip("'") == "t")
        {
            pIdx->Type = DEF_IDX_PRIM;
        }
        else if( this->rowElement(i, 4).strip("'") == GString("true") || this->rowElement(i, 4).strip("'") == "t")
        {
            pIdx->Type = DEF_IDX_UNQ;
        }
        else pIdx->Type = DEF_IDX_DUPL;

        pIdx->Columns = this->rowElement(i, 9).strip("'").strip('{').strip('}').change("\\\"", "");

        pIdx->CreateTime = "N/A";
        pIdx->StatsTime = "N/A";
        pIdx->IsDisabled = "N/A";
        pIdx->DeleteRule = "N/A";
        pIdx->StatsTime = "N/A";


        if( pIdx->Type == DEF_IDX_PRIM )
        {
            pIdx->Stmt= "ALTER TABLE "+tableName+" ADD PRIMARY KEY ("+pIdx->Columns+")";
        }
        else pIdx->Stmt = this->rowElement(i, 8).strip("'")+";";

        addToIdxSeq(indexSeq, pIdx);
        deb("::getIndexInfoExtended, i: "+GString(i)+", currIDx: "+GString(i)+", Name: "+pIdx->Name+", Type: "+pIdx->Type);
    }
}


void postgres::addToIdxSeq(GSeq <IDX_INFO*> *indexSeq, IDX_INFO *pIdx)
{
    for( unsigned long i = 1; i <= indexSeq->numberOfElements(); ++i )
    {
        IDX_INFO *exIdx = indexSeq->elementAtPosition(i);
        if( exIdx->Name == pIdx->Name ) return;
    }
    indexSeq->add(pIdx);
}

GString postgres::getColumnsFromCreateStmt(GString stmt)
{
    if( stmt.occurrencesOf("(") == 0  ) return "N/A";
    //if( stmt.occurrencesOf("(") > 1  ) return "[...]";
    stmt = stmt.strip('\'');
    stmt = stmt.remove(1, stmt.indexOf("("));
    stmt = stmt.remove(stmt.lastIndexOf(")"), 1);
    stmt = stmt.removeAll('\"');
//    GSeq<GString> cols = stmt.split(',');
//    for(int i = 1; i <= cols.numberOfElements(); ++i )
//    {

//    }
    return stmt;
}

/*
GSeq <IDX_INFO*> postgres::getIndexeInfo(GString table)
{

//    this->initAll("use "+m_strCurrentDatabase);

    GString cmd = "select schemaname, indexname, indexdef from pg_catalog.pg_indexes "
     "where schemaname ='"+tabSchema(table)+"' and  tablename ='"+tabName(table)+"' ";

    m_iReadClobData = 1;
    this->initAll(cmd);
    deb("::getIndexeInfo, cmd: "+cmd);
    deb("::getIndexeInfo, found: "+GString(this->numberOfRows()));

    GSeq <IDX_INFO*> indexSeq;

    IDX_INFO * pIdx;
    for(int  i=1; i<=(int)this->numberOfRows(); ++i )
    {
        pIdx = new IDX_INFO;
        deb("::getIndexeInfo, i: "+GString(i));
        GString cols = this->rowElement(i, 3).strip("'");
        cols = cols.subString(cols.indexOf("(")+1, cols.length()).strip();
        cols = cols.subString(1, cols.indexOf(")")-1);


        pIdx->Iidx = GString(i);
        pIdx->Schema = this->rowElement(i, 1).strip("'");
        pIdx->Name = this->rowElement(i, 2).strip("'");
        pIdx->Columns = cols;
        pIdx->CreateTime = "N/A";
        pIdx->StatsTime = "N/A";
        pIdx->IsDisabled = "N/A";
        pIdx->DeleteRule = "N/A";
        pIdx->StatsTime = "N/A";
        pIdx->Stmt = this->rowElement(i, 3).strip("'");

        indexSeq.add(pIdx);
        deb("::fillIndexView, i: "+GString(i)+", currIDx: "+GString(i));
    }
    m_iReadClobData = 0;

    //ForeignKeys
    cmd = "SELECT  conrelid::regclass, conname AS foreign_key, pg_get_constraintdef(oid) as cmd FROM   pg_constraint "
          "WHERE  contype = 'f' AND    connamespace = '"+tabSchema(table)+"'::regnamespace  "
          "AND conrelid::regclass='"+tabName(table)+"'::regclass ORDER  BY conrelid::regclass::text, contype DESC";
    this->initAll(cmd);
    for(int  i=1; i<=(int)this->numberOfRows(); ++i )
    {
        pIdx = new IDX_INFO;
        pIdx->Type        = DEF_IDX_FORKEY;

        deb("::getIndexeInfo, i: "+GString(i));
        pIdx->Name = this->rowElement(i,2).strip("'");
        pIdx->Stmt = this->rowElement(i,3).strip("'");
        indexSeq.add(pIdx);
    }

    //PrimaryKeys
    cmd = "SELECT pg_attribute.attname, format_type(pg_attribute.atttypid, pg_attribute.atttypmod) "
          "FROM pg_index, pg_class, pg_attribute, pg_namespace  WHERE pg_class.oid = '"+tabName(table)+"'::regclass AND "
          "indrelid = pg_class.oid AND nspname = '"+tabSchema(table)+"' AND pg_class.relnamespace = pg_namespace.oid AND "
          "pg_attribute.attrelid = pg_class.oid AND pg_attribute.attnum = any(pg_index.indkey) AND indisprimary";

    this->initAll(cmd);
    for(int  i=1; i<=(int)this->numberOfRows(); ++i )
    {
        pIdx = new IDX_INFO;
        pIdx->Type = DEF_IDX_PRIM;
        pIdx->Stmt = "PRIMARY KEY: "+this->rowElement(i, 1)+" (Type: "+this->rowElement(i,2)+")";
        indexSeq.add(pIdx);
    }
    return indexSeq;
}
*/

GString postgres::getChecks(GString, GString )
{
    return "";
}

GSeq <GString> postgres::getChecksSeq(GString, GString)
{
    GSeq <GString> aSeq;
    return aSeq;
}




GString postgres::getForeignKeyStatement(GString table, GString foreignKeyName )
{
    //this->initAll("use "+m_strCurrentDatabase);
    foreignKeyName = foreignKeyName.strip("'");

    GString out;
    GString cmd =
    "SELECT OBJECT_NAME(f.parent_object_id) t1, "               //TableName,
    " COL_NAME(fc.parent_object_id,fc.parent_column_id) t2, "   //ColName
    " OBJECT_NAME(f.referenced_object_id) t3, "                 //referenced table
    " OBJECT_NAME(f.object_id) t4, "                            //FKey name
    " COL_NAME(fc.referenced_object_id,fc.referenced_column_id) t5," //referenced col
    " (f.delete_referential_action) t6,"                          //on delete
    " (f.delete_referential_action_desc) t7,"                    //"CASCADE"
    " (f.update_referential_action) t8,"
    " (f.update_referential_action_desc) t9	"
    " FROM sys.foreign_keys AS f INNER JOIN sys.foreign_key_columns AS fc "
          " ON f.OBJECT_ID = fc.constraint_object_id INNER JOIN "
          " sys.tables t  ON t.OBJECT_ID = fc.referenced_object_id "
          " WHERE    OBJECT_NAME (f.parent_object_id) = '"+tabName(table)+"' AND OBJECT_NAME(f.object_id)='"+foreignKeyName+"'";

    GString keyName, cols, refCols;
    deb("::getForeignKeys, cmd: "+cmd);
    this->initAll(cmd);
    out = "";
    if( keyName == this->rowElement(1, 4).strip("'") || keyName == "")
    {
        cols += this->rowElement(1, 2).strip("'") +", ";
        refCols += this->rowElement(1, 5).strip("'") +", ";
        keyName = this->rowElement(1, 4).strip("'");
    }
    if( keyName != this->rowElement(1, 4).strip("'") || 1 == this->numberOfRows() )
    {
        out += "ALTER TABLE "+table+" ADD CONSTRAINT "+this->rowElement(1, 4).strip("'")+" FOREIGN KEY ("+cols.stripTrailing(", ")+") REFERENCES "+
                this->rowElement(1, 3).strip("'")+"("+refCols.stripTrailing(", ")+")";
        if( this->rowElement(1, "t6").strip("'").asInt() == 1 ) out += " ON DELETE "+this->rowElement(1, "t7").strip("'");
        if( this->rowElement(1, "t8").strip("'").asInt() == 1 ) out += " ON UPDATE "+this->rowElement(1, "t9").strip("'");
        keyName = "";
    }
    return out.removeButOne() + ";";
}

int postgres::hasUniqueConstraint(GString tableName)
{

    GSeq <GString>  colSeq;
    if( this->getUniqueCols(tableName, &colSeq)) return 0;
    return colSeq.numberOfElements();
}


int postgres::getUniqueCols(GString table, GSeq <GString> * colSeq)
{

    deb("::getUniqueCols start");
    GString cmd = "SELECT distinct(column_name) FROM information_schema.constraint_column_usage WHERE table_schema='"+tabSchema(table)+"' AND "
                   "table_name='"+tabName(table)+"'";

    deb("getUniqueCols, cmd: "+cmd);
    this->initAll(cmd);
    deb("getUniqueCols, cols: "+GString(this->numberOfRows()));
    if( this->numberOfRows() == 0 ) return 1;
    for(unsigned long i = 1; i <= this->numberOfRows(); ++i )
    {
        colSeq->add(this->rowElement(i, 1).strip("'"));
    }
    return 0;
}

GString postgres::tabName(GString table)
{    
    deb("postgres::tabName: "+table);
    return GStuff::tabName(table).strip("\"");
}
GString postgres::context(GString table)
{
    PMF_UNUSED(table);
    return "";
}

GString postgres::serverVersion( )
{
    this->initAll("select version()");
    if( this->numberOfRows() > 0 ) return this->rowElement(1,1).strip("'");
    return "<Failed to get version>";
}

GString postgres::tabSchema(GString table)
{
    deb("postgres::tabSchema: "+table);
    return GStuff::tabSchema(table).strip("\"");
}

void postgres::createXMLCastString(GString &xmlData)
{
    deb("::createXMLCastString called");
    xmlData = " cast('"+(xmlData)+"' as xml)";
}

int postgres::isBinary(unsigned long row, int col)
{
    if( row < 1 || row > allRowsSeq.numberOfElements() ) return 0;
    GRowHdl *aRow;
    aRow = allRowsSeq.elementAtPosition(row);
    if( row < 1 || (unsigned long) col > aRow->elements() ) return 0;
    return aRow->rowElement(col)->isBinary;
}

int  postgres::isNull(unsigned long row, int col)
{
    if( row < 1 || row > allRowsSeq.numberOfElements() ) return 0;
    GRowHdl *aRow;
    aRow = allRowsSeq.elementAtPosition(row);
    if( col < 1 || (unsigned long) col > aRow->elements() ) return 0;
    deb("::isNull: "+GString(aRow->rowElement(col)->isNull)+", row: "+GString(row)+", col: "+GString(col));
    return aRow->rowElement(col)->isNull;
}

int postgres::isTruncated(unsigned long row, int col)
{
    if( row < 1 || row > allRowsSeq.numberOfElements() ) return 0;
    GRowHdl *aRow;
    aRow = allRowsSeq.elementAtPosition(row);
    if( row < 1 || (unsigned long) col > aRow->elements() ) return 0;
    DATA_CELL *dc = aRow->rowElement(col);
    if( dc == NULL ) return 0;
    return aRow->rowElement(col)->isTruncated;
}
void postgres::deb(GString fnName, GString txt)
{
    if( m_pGDB ) m_pGDB->debugMsg("postgres", m_iMyInstance, "::"+fnName+" "+txt);
}

void postgres::deb(GString text)
{
    if( m_pGDB ) m_pGDB->debugMsg("postgres", m_iMyInstance, text);
}
void postgres::setTruncationLimit(int limit)
{
    //Setting m_iTruncationLimit to 0 -> no truncation
    m_iTruncationLimit = limit;
}
int postgres::uploadLongBuffer( GString cmd, GString data, int isBinary )
{
    PMF_UNUSED(cmd);
    PMF_UNUSED(data);
    PMF_UNUSED(isBinary);
    return -1;
}
GString postgres::cleanString(GString in)
{
    if( in.length() < 2 ) return in;
    if( in[1L] == '\'' && in[in.length()] == '\'' ) return in.subString(2, in.length()-2);
    //if( in[1UL] == '\"' && in[in.length()] == '\"' ) return in.subString(2, in.length()-2);
    return in;
}
int postgres::isLongTypeCol(int i)
{
    if( i < 1 || (unsigned long)i > sqlLongTypeSeq.numberOfElements() ) return 0;
    return sqlLongTypeSeq.elementAtPosition(i);
}
void postgres::getResultAsHEX(int asHex)
{
    PMF_UNUSED(asHex);
//TODO
}
void postgres::setReadUncommitted(short readUncommitted)
{
    m_iReadUncommitted = readUncommitted;
}

void postgres::setGDebug(GDebug *pGDB)
{
    m_pGDB = pGDB;
}
void postgres::setDatabaseContext(GString context)
{
    deb("setting context: "+context);
    m_strCurrentDatabase = context;
    //this->initAll("use "+m_strCurrentDatabase);
}

int postgres::exportAsTxt(int mode, GString sqlCmd, GString table, GString outFile, GSeq <GString>* startText, GSeq <GString>* endText, GString *err)
{
    PMF_UNUSED(mode);
    deb("exportAsTxt start. cmd: "+sqlCmd+", table: "+table+", out: "+outFile);
    GFile f(outFile, GF_APPENDCREATE);
    if( !f.initOK() )
    {
        *err = "Could not open file "+outFile+" for writing.";
        return 1;
    }
    GSeq <GString> aSeq;
    aSeq.add("--------------------------------------- ");
    aSeq.add("-- File created by Poor Man's Flight (PMF) www.leipelt.de");
    aSeq.add("-- Statement: "+sqlCmd);
    aSeq.add("-- ");
    aSeq.add("-- NOTE: LOBs will be given as NULL. ");
    aSeq.add("--------------------------------------- ");
    aSeq.add("");
    aSeq.add("-- Use the following line to set the target database:");
    aSeq.add("-- USE [DataBase] ");
    aSeq.add("");

    aSeq.add("-- SET IDENTITY_INSERT "+table+" ON");

    for(unsigned long i = 1; i <= startText->numberOfElements(); ++i) aSeq.add(startText->elementAtPosition(i));

//    *err = this->readRowData(sqlCmd, 0, 0, 1);
    if(err->length()) return this->sqlCode();

    remove(outFile);


    GString columns = "INSERT INTO "+table+"(";
    for(unsigned long i = 1; i <= this->numberOfColumns(); ++i)
    {
        columns += "["+this->hostVariable(i)+"], ";
    }
    columns = columns.stripTrailing(", ")+") VALUES (";

    deb("exportAsTxt cols is: "+columns);

    GString out, data;
    for(unsigned long i = 1; i <= this->numberOfRows(); ++i)
    {
        out = "";
        for(unsigned long j = 1; j <= this->numberOfColumns(); ++j)
        {
            data = this->rowElement(i, j);
            if( this->isNumType(j))  out += cleanString(data)+", ";
            else if( data == "NULL" )out += data+", ";
            else if( data.occurrencesOf("@DSQL@") ) out +="NULL, ";
            else out += data+", ";
        }
        out = out.stripTrailing(", ") + ")";
        aSeq.add(columns+out);
        deb("exportAsTxt adding  "+out);
        if( aSeq.numberOfElements() > 1000)
        {
            f.append(&aSeq);
            aSeq.removeAll();
            deb("exportAsTxt appending to "+outFile);
        }
    }
    for(unsigned long i = 1; i <= endText->numberOfElements(); ++i) aSeq.add(endText->elementAtPosition(i));
    aSeq.add("-- SET IDENTITY_INSERT "+table+" OFF");
    f.append(&aSeq);

    return 0;
}
int postgres::deleteTable(GString tableName)
{
    this->initAll("drop table "+tableName);
    this->sqlError();
    return sqlCode();
}


GString postgres::fillChecksView(GString, int)
{
    return "";
}

postgres::RowData::~RowData()
{
    rowDataSeq.removeAll();
}
void postgres::RowData::add(GString data)
{
    rowDataSeq.add(data);
}
GString postgres::RowData::elementAtPosition(int pos)
{
    if( pos < 1 || pos > (int)rowDataSeq.numberOfElements() ) return "";
    return rowDataSeq.elementAtPosition(pos);
}
int postgres::getHeaderData(int pos, GString * data)
{
    if( pos < 1 || pos > (int)headerSeq.numberOfElements()) return 1;
    *data = headerSeq.elementAtPosition(pos);
    return 0;
}

int postgres::getRowData(int row, int col, GString * data)
{
    if( row < 1 || row > (int)rowSeq.numberOfElements() ) return 1;
    if( col < 1 || col > (int)rowSeq.elementAtPosition(row)->numberOfElements() ) return 1;
    *data = rowSeq.elementAtPosition(row)->elementAtPosition(col);
    return 0;
}

unsigned long postgres::RowData::numberOfElements()
{
    return rowDataSeq.numberOfElements();
}
unsigned long postgres::getHeaderDataCount()
{
    return headerSeq.numberOfElements();
}
unsigned long postgres::getRowDataCount()
{
    return rowSeq.numberOfElements();
}

int postgres::isTransaction()
{
    return m_iIsTransaction;
}

void postgres::clearSequences()
{
    RowData *pRowData;
    while( !rowSeq.isEmpty() )
    {
        pRowData = rowSeq.firstElement();
        delete pRowData;
        rowSeq.removeFirst();
    }
    headerSeq.removeAll();
    columnFunctionSeq.removeAll();
}

GString postgres::getDdlForView(GString tableName)
{
    this->initAll("select * from "+tableName, 1);
    GString cols;
    for(unsigned long i = 1; i <= this->numberOfColumns();++i)
    {
        cols += "\""+this->hostVariable(i)+"\", ";
    }
    cols = "(" + cols.stripTrailing(", ") + ") ";

    this->setCLOBReader(1);
    this->initAll("SELECT VIEW_DEFINITION FROM INFORMATION_SCHEMA.VIEWS WHERE TABLE_SCHEMA='"+ tabSchema(tableName)+"' AND TABLE_NAME='"+tabName(tableName)+"'");
    this->setCLOBReader(1);
    if( this->numberOfRows() == 0 ) return "";
    GString viewCmd = cleanString(this->rowElement(1, 1).strip());
    if( !viewCmd.length()) return "This view is not owned by a currently enabled role, so no info available.";
    return "CREATE VIEW "+tableName+"\n"+cols+"\nAS "+viewCmd +"; ";
}

void postgres::setAutoCommmit(int )
{

}

int postgres::execByDescriptor( GString cmd, GSeq <GString> *dataSeq)
{
    PMF_UNUSED(cmd);
    PMF_UNUSED(dataSeq);
    return -1;
}
int postgres::execByDescriptor( GString cmd, GSeq <GString> *dataSeq, GSeq <int> *typeSeq,
                                GSeq <short>* sqlVarLengthSeq, GSeq <int> *forBitSeq )
{
    PMF_UNUSED(cmd);
    PMF_UNUSED(dataSeq);
    PMF_UNUSED(typeSeq);
    PMF_UNUSED(sqlVarLengthSeq);
    PMF_UNUSED(forBitSeq);
    return -1;
}
long postgres::uploadBlob(GString cmd, char * buffer, long size)
{
    PMF_UNUSED(cmd);
    PMF_UNUSED(buffer);
    PMF_UNUSED(size);
    return -1;
}

long postgres::retrieveBlob( GString cmd, GString &blobFile, int writeFile )
{
    PMF_UNUSED(cmd);
    PMF_UNUSED(blobFile);
    PMF_UNUSED(writeFile);
    return -1;
}

void postgres::currentConnectionValues(CON_SET * conSet)
{
    conSet->DB = m_strDB;
    conSet->Host = m_strHost;
    conSet->PWD = m_strPWD;
    conSet->UID = m_strUID;
    conSet->Port = m_strPort;
    conSet->CltEnc = m_strEncoding;
    conSet->Type = _POSTGRES;
    conSet->Options = m_strOptions;
    conSet->PwdCmd = m_strPwdCmd;
}

GString postgres::lastSqlSelectCommand()
{
    return m_strLastSqlSelectCommand;;
}

TABLE_PROPS postgres::getTableProps(GString tableName)
{
    TABLE_PROPS tableProps;
    tableProps.init();

    this->initAll("SELECT TABLE_TYPE FROM information_schema.TABLES where TABLE_SCHEMA='"+ tabSchema(tableName)+"' AND TABLE_NAME='"+tabName(tableName)+"'");
    if( rowElement(1,1).strip("'") == "VIEW" ) tableProps.TableType = TYPE_TYPED_VIEW;
    else if( rowElement(1,1).strip("'") == "BASE TABLE" ) tableProps.TableType = TYPE_TYPED_TABLE;
    else if( rowElement(1,1).strip("'") == "SYSTEM VIEW" ) tableProps.TableType = TYPE_TYPED_VIEW;

    return tableProps;
}

int postgres::tableIsEmpty(GString tableName)
{
    GString err = this->initAll("select top 1 * from " + tableName);
    if( this->numberOfRows() == 0 || err.length() ) return 1;
    return 0;
}

GString postgres::addQuotes(GString in)
{
    return "\"" + in + "\"";
}

int postgres::deleteViaFetch(GString tableName, GSeq<GString> * colSeq, int rowCount, GString whereClause)
{
    GString cmd;
    if( colSeq->numberOfElements() == 0 )
    {
        cmd = "DELETE FROM "+tableName;
        if( whereClause.length() ) cmd += " WHERE "+whereClause;
        GString err = this->initAll(cmd, rowCount);
        if( err.length() ) return sqlCode();
        return 0;
    }


    cmd = "DELETE FROM "+tableName +" WHERE (";
    for( unsigned long i = 1; i <= colSeq->numberOfElements(); ++i )
    {
        cmd += addQuotes(colSeq->elementAtPosition(i))+",";
    }
    cmd = cmd.stripTrailing(",") + ") in (select ";
    for( unsigned long i = 1; i <= colSeq->numberOfElements(); ++i )
    {
        cmd += addQuotes(colSeq->elementAtPosition(i))+",";
    }
    cmd = cmd.stripTrailing(",");
    if( whereClause.length() ) cmd += " from "+tableName+" WHERE "+whereClause+" limit 2000)";
    else cmd += " from "+tableName+" limit 2000)";
    GString err = this->initAll(cmd);
    deb("deleteViaFetch: cmd: "+cmd+"\nErr: "+err);
    if( err.length() ) return sqlCode();
    this->commit();
    return 0;
}

void postgres::setCLOBReader(short readCLOBData )
{
    m_iReadClobData = readCLOBData;
}

void postgres::clearPgRes()
{
	if( !m_pgConn ) return;
    char* sqlCode = NULL;
    int count = 0;
    if(m_pRes)
    {
        sqlCode = PQresultErrorField(m_pRes, PG_DIAG_SQLSTATE);
        count = PQntuples(m_pRes);
		if( sqlCode) deb("clearPgRes, sqlCode: "+GString(sqlCode));
		deb("clearPgRes, count: "+GString(count));
    }    
    PQclear(m_pRes);
    m_pRes = NULL;
}

bool postgres::isColFunction(GString in)
{
    for(int i = 1; i <= (int)columnFunctionSeq.numberOfElements(); ++i )
    {
        if(in.upperCase() == columnFunctionSeq.elementAtPosition(i).upperCase() ) return true;
    }
    return false;
}

void postgres::fillReservedKeySeq()
{
    columnFunctionSeq.removeAll();

    columnFunctionSeq.add("?column?");
    columnFunctionSeq.add("lower");
    columnFunctionSeq.add("overlay");
    columnFunctionSeq.add("substring");
    columnFunctionSeq.add("trim");
    columnFunctionSeq.add("upper");
    columnFunctionSeq.add("ascii");
    columnFunctionSeq.add("btrim");
    columnFunctionSeq.add("chr");
    columnFunctionSeq.add("concat");
    columnFunctionSeq.add("concat_ws");
    columnFunctionSeq.add("convert");
    columnFunctionSeq.add("convert_from");
    columnFunctionSeq.add("convert_to");
    columnFunctionSeq.add("decode");
    columnFunctionSeq.add("encode");
    columnFunctionSeq.add("format");
    columnFunctionSeq.add("initcap");
    columnFunctionSeq.add("left");
    columnFunctionSeq.add("lpad");
    columnFunctionSeq.add("min");
    columnFunctionSeq.add("max");
    columnFunctionSeq.add("ltrim");
    columnFunctionSeq.add("md5");
    columnFunctionSeq.add("quote_ident");
    columnFunctionSeq.add("quote_literal");
    columnFunctionSeq.add("quote_nullable");
    columnFunctionSeq.add("regexp_matches");
    columnFunctionSeq.add("regexp_replace");
    columnFunctionSeq.add("regexp_split_to_array");
    columnFunctionSeq.add("regexp_split_to_table");
    columnFunctionSeq.add("repeat");
    columnFunctionSeq.add("replace");
    columnFunctionSeq.add("reverse");
    columnFunctionSeq.add("right");
    columnFunctionSeq.add("rpad");
    columnFunctionSeq.add("rtrim");
    columnFunctionSeq.add("split_part");
    columnFunctionSeq.add("substr");
    columnFunctionSeq.add("to_ascii");
    columnFunctionSeq.add("to_hex");
    columnFunctionSeq.add("translate");
}

/******************************************************************
 *
 *  ifdef: Use QT for some tasks
 *
 *****************************************************************/
#ifdef  QT4_DSQL
void postgres::connectSlot(QObject * pPmf, const char* slotName)
{
    m_slotName = slotName;
    m_pParent  = pPmf;
    //printf("connectSlot called, connecting slot for instance %i OK\n", m_iMyInstance);
    QObject::connect(this, SIGNAL(sendMessage(GString)), pPmf, slotName);
    //QObject::connect(this, &DSQLPlugin::sendMessage, pPmf, slotName);
}

GString postgres::getIdenticals(GString table, QWidget*, QListWidget *, short )
{

    GString message = "SELECT * FROM "+table;
    GString retString = "";
    deb("::getIdenticals, cmd: "+message);


    return retString;
}

void postgres::writeToLB(QListWidget * pLB, GString message)
{
    for( int i = 0; i < pLB->count(); ++i )
        if( GString(pLB->item(i)->text()) == message ) return;
    new QListWidgetItem(message, pLB);
}


GString  postgres::fillIndexView(GString table, QWidget* parent, QTableWidget *pWdgt)
{
    PMF_UNUSED(parent);
    //Clear data:
    while( pWdgt->rowCount() ) pWdgt->removeRow(0);

    GString id, name, cols, unq, crt, mod, dis;
    int indexID = -1;
    //this->initAll("use "+m_strCurrentDatabase);

    GString cmd = "select i.index_id, i.name, c.name,  i.is_primary_key, i.is_unique_constraint,"
            "create_date, modify_date, i.is_disabled "
            "from sys.tables t  inner join sys.schemas s on t.schema_id = s.schema_id "
            "inner join sys.indexes i on i.object_id = t.object_id "
            "inner join sys.index_columns ic on ic.object_id = t.object_id "
            "inner join sys.columns c on c.object_id = t.object_id and ic.column_id = c.column_id "
            "where s.name='"+tabSchema(table)+"' and t.name='"+tabName(table)+"'";
    this->initAll(cmd);
    deb("::fillIndexView, cmd: "+cmd);
    deb("::fillIndexView, found: "+GString(this->numberOfRows()));

    pWdgt->setColumnCount(7);

    QTableWidgetItem * pItem;
    int i = 0;
    pItem = new QTableWidgetItem("IndexID"); pWdgt->setHorizontalHeaderItem(i++, pItem);
    pItem = new QTableWidgetItem("Name"); pWdgt->setHorizontalHeaderItem(i++, pItem);
    pItem = new QTableWidgetItem("Columns"); pWdgt->setHorizontalHeaderItem(i++, pItem);
    pItem = new QTableWidgetItem("Type"); pWdgt->setHorizontalHeaderItem(i++, pItem);
    pItem = new QTableWidgetItem("Created"); pWdgt->setHorizontalHeaderItem(i++, pItem);
    pItem = new QTableWidgetItem("Modified"); pWdgt->setHorizontalHeaderItem(i++, pItem);
    pItem = new QTableWidgetItem("IsDisabled"); pWdgt->setHorizontalHeaderItem(i++, pItem);

    int row = 0;
    for(int  i=1; i<= (int)this->numberOfRows(); ++i )
    {
        deb("::fillIndexView, i: "+GString(i));
        if( this->rowElement(i, 1).strip("'").asInt() != indexID )
        {
            deb("::fillIndexView, i: "+GString(i)+", indexChg, new: "+GString(indexID));
            if( cols.length() )
            {
                cols = cols.stripTrailing(", ");
                createIndexRow(pWdgt, row++, id, name, cols, unq, crt, mod, dis);
            }
            id   = this->rowElement(i, 1);
            name = this->rowElement(i, 2);
            cols = "";
            if( this->rowElement(i, 4) == "'1'" ) unq = "Primary Key";
            else if( this->rowElement(i, 5) == "'1'" ) unq = "Unique Key";
            else unq = "";
            crt = this->rowElement(i, 6);
            mod = this->rowElement(i, 7);
            dis = this->rowElement(i, 8);
                        indexID = this->rowElement(i, 1).strip("'").asInt();
                        deb("::fillIndexView, i: "+GString(i)+", currIDx: "+GString(id)+", cols: "+cols);
        }
        cols += this->rowElement(i, 3).strip("'")+", ";
        deb("::fillIndexView, i: "+GString(i)+", currIDx: "+GString(id)+", cols: "+cols);
    }
    if( cols.length() )
    {
        cols = cols.stripTrailing(", ");
        createIndexRow(pWdgt, row++, id, name, cols, unq, crt, mod, dis);
        deb("::fillIndexView, final: "+GString(id)+", cols: "+cols);
    }
    return "";
}

GString postgres::setEncoding(GString encoding)
{
    deb("setEncoding, in: "+encoding);
    //if( m_strEncoding == encoding ) return "";
    if(!encoding.strip().length()) return "";
    m_strEncoding = encoding;
    PQexec(m_pgConn, "SET CLIENT_ENCODING TO '"+encoding+"'; ");
    return "";
    //return this->initAll();
}

void postgres::getAvailableEncodings(GSeq<GString> *encSeq)
{
    encSeq->add("BIG5");
    encSeq->add("EUC_CN");
    encSeq->add("EUC_JP");
    encSeq->add("EUC_JIS_2004");
    encSeq->add("EUC_KR");
    encSeq->add("EUC_TW");
    encSeq->add("GB18030");
    encSeq->add("GBK");
    encSeq->add("ISO_8859_5");
    encSeq->add("ISO_8859_6");
    encSeq->add("ISO_8859_7");
    encSeq->add("ISO_8859_8");
    encSeq->add("JOHAB");
    encSeq->add("KOI8R");
    encSeq->add("KOI8U");
    encSeq->add("LATIN1");
    encSeq->add("LATIN2");
    encSeq->add("LATIN3");
    encSeq->add("LATIN4");
    encSeq->add("LATIN5");
    encSeq->add("LATIN6");
    encSeq->add("LATIN7");
    encSeq->add("LATIN8");
    encSeq->add("LATIN9");
    encSeq->add("LATIN10");
    encSeq->add("MULE_INTERNAL");
    encSeq->add("SJIS");
    encSeq->add("SHIFT_JIS_2004");
    encSeq->add("SQL_ASCII");
    encSeq->add("UHC");
    encSeq->add("UTF8");
    encSeq->add("WIN866");
    encSeq->add("WIN874");
    encSeq->add("WIN1250");
    encSeq->add("WIN1251");
    encSeq->add("WIN1252");
    encSeq->add("WIN1253");
    encSeq->add("WIN1254");
    encSeq->add("WIN1255");
    encSeq->add("WIN1256");
    encSeq->add("WIN1257");
    encSeq->add("WIN1258");
}

void postgres::createIndexRow(QTableWidget *pWdgt, int row,
        GString id, GString name, GString cols, GString unq, GString crt, GString mod, GString dis)
{
    if( !id.length() ) return;
    deb("::fillIndexView, createRow, id: "+id);
    int j = 0;
    QTableWidgetItem * pItem;
    pWdgt->insertRow(pWdgt->rowCount());
    pItem = new QTableWidgetItem(); pItem->setText(id);   pWdgt->setItem(row, j++, pItem);
    pItem = new QTableWidgetItem(); pItem->setText(name); pWdgt->setItem(row, j++, pItem);
    pItem = new QTableWidgetItem(); pItem->setText(cols); pWdgt->setItem(row, j++, pItem);
    pItem = new QTableWidgetItem(); pItem->setText(unq);  pWdgt->setItem(row, j++, pItem);
    pItem = new QTableWidgetItem(); pItem->setText(crt);  pWdgt->setItem(row, j++, pItem);
    pItem = new QTableWidgetItem(); pItem->setText(mod);  pWdgt->setItem(row, j++, pItem);
    pItem = new QTableWidgetItem(); pItem->setText(dis);  pWdgt->setItem(row, j++, pItem);

}
#endif
/******************************************************************
 *
 *  END ifdef: Use QT for some tasks
 *
 *****************************************************************/




