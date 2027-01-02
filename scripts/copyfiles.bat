@echo off

if "%~1"=="" (
	echo Please provide a valid path.
	exit /b 1
)

if exist "%~1\" (
    copy /Y text/KEYWORDS.TXT "%~1\"
    copy /Y images/SPLASH.JPG "%~1\"
    copy /Y model/MODELQ80.BIN "%~1\"
    copy /Y model/TOKENS.BIN "%~1\"
) else (
	echo "%~1" does not exist.
	exit /b 1
)
