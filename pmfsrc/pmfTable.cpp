#include "pmfTable.h"


PmfTable::PmfTable(DSQLPlugin *pDSQL, GString fullTableName)
{
    m_pDSQL = new DSQLPlugin(*pDSQL);
    m_fullTableName = fullTableName;
    m_tableSchema = m_pDSQL->tabSchema(m_fullTableName);
    m_tableName = m_pDSQL->tabName(m_fullTableName);
    this->init();
}

PmfTable::PmfTable(DSQLPlugin* pDSQL, GString tableSchema, GString tableName)
{
    m_pDSQL = new DSQLPlugin(*pDSQL);
    m_fullTableName = tableSchema+"."+tableName;
    m_tableSchema = tableSchema.strip("\"");
    m_tableName = tableName.strip("\"");
}
PmfTable::~PmfTable()
{
    delete m_pDSQL;
    m_colSeq.removeAll();
    m_unqColNameSeq.removeAll();
}

int PmfTable::reInit()
{
    return this->init();
}

int PmfTable::init()
{
    m_viewStatement = "";
    m_createStatement = "";

    TABLE_PROPS props = m_pDSQL->getTableProps(m_fullTableName);
    _baseTabName = props.BaseTabName;
    _baseTabSchema = props.BaseTabSchema;
    _tableType = props.TableType;

    GSeq<COL_SPEC*> m_colDescSeq;
    if( _tableType == TYPE_ALIAS )
    {
        m_pDSQL->getColSpecs(_baseTabSchema+"."+_baseTabName, &m_colDescSeq);
    }
    else m_pDSQL->getColSpecs(m_fullTableName, &m_colDescSeq);

    for(int i = 1; i <= (int)m_colDescSeq.numberOfElements(); ++i)
    {
        m_colSeq.add(new PmfColumn(m_colDescSeq.elementAtPosition(i)));
    }
    m_colDescSeq.removeAll();

    m_pDSQL->getUniqueCols(m_fullTableName, &m_unqColNameSeq);
    return 0;
}

GString PmfTable::quotedName()
{
    m_fullTableName = m_fullTableName.stripLeading("\"").stripTrailing("\"");
    return "\"" + m_fullTableName + "\"";
}

GString PmfTable::unQuotedName()
{
    return GString(m_fullTableName).removeAll('\"');
}

GString PmfTable::tabName()
{
    return m_tableName;
}

GString PmfTable::tabSchema()
{
    return m_tableSchema;
}

GString PmfTable::context()
{
    return m_pDSQL->tabSchema(m_fullTableName);
}

int PmfTable::columnCount()
{
    return m_colSeq.numberOfElements();
}

PmfColumn* PmfTable::column(int i)
{
    if( i <= 0 || i > (int)m_colSeq.numberOfElements() ) return NULL;
    return m_colSeq.elementAtPosition(i);
}

PmfColumn* PmfTable::column(GString colName)
{
    for(int i = 1; i <= (int)m_colSeq.numberOfElements(); ++i )
    {
        if( m_colSeq.elementAtPosition(i)->colName() == colName ) return m_colSeq.elementAtPosition(i);
    }
    return NULL;
}

GString PmfTable::createTabStmt()
{
    if( m_createStatement.length() ) return m_createStatement;

    GString out, defVal, colLen, colName;
    out = ("CREATE TABLE "+m_fullTableName+" (\n" );
    for(int i = 1; i <= (int)m_colSeq.numberOfElements(); ++i )
    {
        PmfColumn *pmfCol = m_colSeq.elementAtPosition(i);

        if( m_pDSQL->getDBType() == MARIADB )colName = "    " +pmfCol->colName()+ "    ";
        else colName = "    \"" +pmfCol->colName()+ "\"    ";


        if( pmfCol->defaultVal().length() ) defVal = " DEFAULT "+pmfCol->defaultVal();
        else defVal = " ";

        if( pmfCol->colLength() == "N/A" ) colLen = " ";
        else if( pmfCol->colLength() == "NULL" ) colLen = " ";
        else colLen = "("+pmfCol->colLength() +") ";

        out += colName + pmfCol->colTypeName() +" " + colLen + pmfCol->nullable()+" "+pmfCol->misc()+" "+defVal;

        if( i < (int)m_colSeq.numberOfElements() ) out = out.strip()+",\n";
        else out+="\n";
    }
    if( m_pDSQL->getDBType() == DB2ODBC || m_pDSQL->getDBType() == DB2 ) out = out.stripTrailing(",")+")";
    else out = out.stripTrailing(",")+");\n\n";
    m_createStatement = out;

    if( m_pDSQL->getDBType() == POSTGRES )
    {
        GString cmd = "SELECT tableowner from pg_catalog.pg_tables where schemaname='"+tabSchema()+"' and ";
        cmd += "tablename='"+tabName()+"'";
        GString err = m_pDSQL->initAll(cmd);
        if( err.length() == 0 && m_pDSQL->numberOfRows() == 1)
        {
            m_createStatement += "alter table "+m_fullTableName+" owner to \""+m_pDSQL->rowElement(1,1).strip("'")+"\"";
        }
    }
    return m_createStatement;
}

GString PmfTable::ddlForView()
{
    if( m_viewStatement.length() ) return m_viewStatement;

    if( _tableType == TYPE_TYPED_VIEW || _tableType == TYPE_UNTYPED_VIEW )
    {
        m_viewStatement = m_pDSQL->getDdlForView(m_fullTableName);
    }
    else m_viewStatement = "";
    return m_viewStatement;
}

int PmfTable::uniqueColCount()
{
    return m_unqColNameSeq.numberOfElements();
}

GString PmfTable::uniqueColName(int i)
{
    if( i < 1 || i > (int)m_unqColNameSeq.numberOfElements() ) return "";
    return m_unqColNameSeq.elementAtPosition(i);
}

void PmfTable::deb(GString msg)
{
    printf("PmfTable> %s\n", (char*)msg);
}
