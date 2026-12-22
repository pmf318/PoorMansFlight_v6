
############################
# SET VERSION HERE 
############################

 
 
PMF_VERSION = $$(PMF_BLD_VER)
message(From SET2: $$PMF_VERSION)
#message(From SET4: $$(PMF_BLD_VER))

isEmpty(PMF_VERSION){
        PMF_VERSION=6012
}


TARGET= db2dsql
OBJECTS_DIR=./obj
DESTDIR=../../../plugins
CONFIG+=release
QMAKE_CLEAN += *.c 
QMAKE_CLEAN +=PMF*.cpp 
QMAKE_CLEAN +=PMF*.sqc

################################
######## Use QT for some tasks.
######## Remove for pure C/C++
DEFINES += QT_GTHREAD
DEFINES += QT4_DSQL
DEFINES += MAP_GQSTRING
DEFINES += UDB_QT4
DEFINES += DEBUG_GUI
###############################
CONFIG += THREAD
BLD_DEBUG = $$(PMF_BLD_DEBUG)
!isEmpty(BLD_DEBUG){
	message("db2dsql -->DEBUG")
	CONFIG += debug
	CONFIG+=DEBUG
}
unix{
    CONFIG+=debug
}

unix{
QMAKE_CXXFLAGS += -Wno-narrowing
}

## Qt5 doc mentions this, but at least for now it's apparently not needed.
#CONFIG+=create_prl


### from qt5 up
QT += widgets

IS_MSVC_STATIC = $$(MSVC_STATIC)
!isEmpty(IS_MSVC_STATIC){
	DEFINES += MSVC_STATIC_BUILD
}


CONFIG+=plugin
TEMPLATE=lib
DEFINES += NO_QT
win32-msvc{
	CONFIG  += dll
	DEFINES+=STATIC
	DEFINES += MAKE_VC
	DEFINES -= UNICODE
	CONFIG-=embed_manifest_dll
}
win32-g++{
        CONFIG  += dll
        DEFINES+=STATIC
        DEFINES += __MINGW32__
        DEFINES -= UNICODE
        CONFIG-=embed_manifest_dll
        QMAKE_CXXFLAGS_WARN_ON += -Wno-narrowing
}

### call precomp or gen_bnd.cmd to precompile dsqlobj.sqc 
### and generate the BIND file. 

QMAKE_EXTRA_TARGETS+=bindtarget
win32{

       # SOURCES += PMF$${PMF_VERSION}W.cpp
message(++++Building win32)
        bindtarget.target=PMF$${PMF_VERSION}W.cpp
        bindtarget.commands = gen_bnd.cmd $$db $${PMF_VERSION}W $$uid $$pwd
	bindtarget.depends = FORCE
	bindtarget.CONFIG += no_link
	bindtarget.variable_out = SOURCES
	PRE_TARGETDEPS += PMF$${PMF_VERSION}W.cpp
	SOURCES += PMF$${PMF_VERSION}W.cpp


}
unix:!macx{
message(++++Building NOT MAC)
        bindtarget.target=PMF$${PMF_VERSION}L.cpp
        bindtarget.commands = ./precomp $$db PMF$${PMF_VERSION}L ../../../plugins $$uid $$pwd
#	bindtarget.depends = FORCE

}

win32{
message(++++PreTarget win32)

#        QMAKE_POST_LINK=del "PMF$${PMF_VERSION}W.*"
	QMAKE_POST_LINK+=del "..\..\..\plugins\db2dsql.exp"	
        QMAKE_POST_LINK+=del "..\..\..\plugins\db2dsql.a"
	QMAKE_POST_LINK+=del "..\..\..\plugins\db2dsql.lib"	

}
unix:!macx{
message(++++PreTarget NOT MAC)
        PRE_TARGETDEPS+=PMF$${PMF_VERSION}L.cpp
##	QMAKE_POST_LINK=rm PMF$${PMF_VERSION}L.*
}



INCLUDEPATH += ../../glengine/inc
INCLUDEPATH += .
unix{
	INCLUDEPATH += $(HOME)/sqllib/include
}
win32{
	INCLUDEPATH += $$(DB2PATH)/include
	message(++++++++DB2PATH: $$(DB2PATH))
	message(++++++++INCPATH: $$(INCLUDEPATH))
}


INCLUDEPATH += ../../inc

CONFIG += qt

win32{
#        system(python3 $$PWD/generator.py > PMF$${PMF_VERSION}W.cpp)
#	PRE_TARGETDEPS += PMF$${PMF_VERSION}W.cpp
#	SOURCES += PMF$${PMF_VERSION}W.cpp
}
unix:!macx{
        SOURCES += PMF$${PMF_VERSION}L.cpp
}
HEADERS += dsqlobj.hpp
unix{
#    HEADERS += ../../inc/growhdl.hpp
#    HEADERS += ../../inc/gstring.hpp
#    HEADERS += ../../inc/gstuff.hpp
#    HEADERS += ../../inc/gdebug.hpp
#    HEADERS += ../../inc/gfile.hpp
#    HEADERS += ../../inc/gthread.hpp
#    HEADERS += ../../inc/seqitem.hpp
#    HEADERS += ../../inc/gseq.hpp

#    SOURCES += ../../base/gstring/gstring.cpp
#    SOURCES += ../../base/gstuff/gstuff.cpp
#    SOURCES += ../../base/gdebug/gdebug.cpp
#    SOURCES += ../../base/gfile/gfile.cpp
#    SOURCES += ../../base/gthread/gthread.cpp
#    SOURCES += ../../base/seqitem/seqitem.cpp
#   SOURCES += ../../base/gseq/gseq.cpp
#    SOURCES += ../../base/growhdl/growhdl.cpp
}


############ link
unix{
    LIBS+=-L$(HOME)/sqllib/lib -ldb2
    LIBS+=../../lib/libglengineQT.a
}
win32-g++{
    LIBS+=-L$(HOME)/sqllib/lib
    LIBS+=../../lib/libglengineQT.a
    LIBS += $$(DB2PATH)/lib/win32/db2api.lib
    LIBS += $$(DB2PATH)/lib/win32/db2cli.lib

}

win32-msvc{
	contains(QMAKE_TARGET.arch, x86_64) {	
		LIBS += $$(DB2PATH)/lib/db2api.lib
		LIBS += $$(DB2PATH)/lib/db2cli.lib
		LIBS += WS2_32.lib user32.lib
		LIBS += ../../lib/glengineQT.lib
	} 
	else
	{
		LIBS += $$(DB2PATH)/lib/win32/db2api.lib
		LIBS += $$(DB2PATH)/lib/win32/db2cli.lib
		LIBS += WS2_32.lib user32.lib
		LIBS += ../../lib/glengineQT.lib
	}
	!isEmpty(IS_MSVC_STATIC){
		CONFIG+=STATIC
		DEFINES += STATIC	
	}	
}
   
win32-msvc{
	QMAKE_POST_LINK+=del "..\..\..\plugins\db2dsql.exp"
	QMAKE_POST_LINK+=del "..\..\..\plugins\db2dsql.lib"
	QMAKE_POST_LINK+=del "..\..\..\plugins\db2dsql.dll.manifest"	
}
