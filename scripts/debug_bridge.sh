#!/bin/sh

LIBDEBUG=/usr/lib/debuginfo/debug_functions.sh

if [ ! -f "$LIBDEBUG" ]; then
    echo "No debug library found : $LIBDEBUG"
    exit 1
fi

. $LIBDEBUG

BRIDGES="br-lan br-guest"

dump_bridge()
{
	show_title "show bridge($1) information"
	show_cmd brctl show $1
	show_title "show bridge stp information"
	show_cmd brctl showstp $1
	show_title "show bridge macs information"
	show_cmd brctl showmacs $1
}

for BRIDGE in $BRIDGES
do
	dump_bridge $BRIDGE
done

