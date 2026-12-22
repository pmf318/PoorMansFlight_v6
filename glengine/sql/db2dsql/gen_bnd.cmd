

db2cmd -c -w -i "precomp_win %1 %2 %3"

rem if "%3" == "" goto :local
rem db2 connect to %1 user %3 using %4
rem goto :precompile
rem 
rem :local
rem db2 connect to %1 
rem 
rem :precompile
rem rem Do not edit this:
rem del PMF*.cpp
rem del PMF*.bnd
rem copy dsqlobj.sqc PMF%2.sqc
rem db2 prep PMF%2.sqc bindfile using PMF%2.bnd
rem copy PMF%2.c PMF%2.cpp
rem del PMF%2.c
rem copy PMF%2.bnd ..\..\..\plugins
