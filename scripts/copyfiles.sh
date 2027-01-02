#!/bin/bash
#
# Copy project files to an SDCard
#

if [[ -z $1 ]]; then
	echo "Please provide a valid path."
	exit 1
fi

if [[ -d $1 ]]; then
	cp text/KEYWORDS.TXT $1
	cp images/SPLASH.JPG $1
	cp model/MODELQ80.BIN $1
	cp model/TOKENS.BIN $1
else
	echo "$1 does not exist."
	exit 1
fi


