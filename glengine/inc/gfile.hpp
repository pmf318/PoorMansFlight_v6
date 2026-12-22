//
//  This file is part of PMF (Poor Man's Flight), see README.PMF for details
//  Author: Gregor Leipelt (gregor@leipelt.de)  (C) G. Leipelt 
//


#ifndef _GFILE_
#define _GFILE_

#ifdef  __IBMCPP__
#define MAKE_VA
#define NO_QT
#endif

#ifdef  _MSC_VER
  #ifndef MAKE_VC
    #define MAKE_VC
  #endif
#endif

//************** Visual C++ ********************
#ifdef MAKE_VC
   #define DllImport   __declspec( dllimport )
   #define DllExport   __declspec( dllexport )
   #define VCExport DllExport
#else
   #define VCExport   
#endif
//(************** Visual C++ END *****************

//************** Visual Age *********************
#ifdef MAKE_VA
#ifdef MakeGFile
  #define GFileExp_Imp _Export
#else
  #define GFileExp_Imp _Import
//  #pragma library( "GFile.LIB" )
  #pragma library( "GLEngine.LIB" )
#endif
#endif
//************** Visual Age END *****************



#include <stdio.h>
#include <stdlib.h>
#include <iostream>
#include <string.h>
#include <gstring.hpp>
#include <gseq.hpp>
#include <gdebug.hpp>

#define GF_NOCREATE 1
#define GF_OVERWRITE 2
#define GF_APPENDCREATE 3
#define GF_READONLY 4

#ifdef MakeGFile
  class GFileExp_Imp GFile
#else
  class GFile
#endif
{
private:
   GString fileName;
   int init;
   GSeq <GString> m_seqLines;
   void tm(GString  message);
   GDebug * m_pGDeb;
   int seqToFile(GSeq <GString> * aSeq, GString mode);
   int fillSeq();
   //FILE * gFopen(GString fileName, GString mode);
   

public:
   VCExport   GString version();
   VCExport   GFile(GDebug * m_pGDeb = NULL);
   VCExport   GFile(GString fileName, int action = GF_NOCREATE, GDebug * m_pGDeb = NULL);
   VCExport   ~GFile();
   VCExport   int readFile(GString fileName);

   VCExport   GString getKey(GString key, GString sep = "=", GString rem = "#");
   VCExport   int writeToNewLine(GString line);
   VCExport   int writeLine(GString line);
   VCExport   int replaceLine(GString key, GString line, GString sep="=", GString rem = "#", int add=0);
   VCExport   int addOrReplaceLine(GString key, GString line, GString sep="=", GString rem = "#");
   VCExport   int replaceAt(int pos, GString line );
   VCExport   int removeAt(int pos);
   VCExport   int setFileName(GString fName, int action = GF_NOCREATE);
   VCExport   int initOK();
   VCExport   int overwrite(GSeq <GString> * aSeq);
   VCExport   int append(GSeq <GString> * aSeq);
   VCExport   GString getLine(int index);
   VCExport   int lines();
   VCExport   int addLine(GString line);
   VCExport   GString initLineCrs();
   VCExport   int nextLineCrs();
   VCExport   GString lineAtCrs();
   VCExport   int addLineForOS(GString line);
   VCExport   static int fileExists(GString file);
   VCExport    static FILE * gFopen(GString fileName, GString mode);

};
#endif


