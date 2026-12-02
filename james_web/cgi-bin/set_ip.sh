#!/bin/bash
echo "Content-type: text/html" # Tells the browser what kind of content to expect
echo "" # An empty line. Mandatory, if it is missed the page content will not load
echo "<h2>Destination IP</h2>"

# read the form data sent by the browser, it looks like: ip=192.168.0.178
read -r -n "$CONTENT_LENGTH" BODY
IP="${BODY#ip=}"

# check that it is four numbers from 0 to 255 separated by dots
VALID=1
if [[ ! "$IP" =~ ^[0-9]{1,3}\.[0-9]{1,3}\.[0-9]{1,3}\.[0-9]{1,3}$ ]]; then
    VALID=0
else
    IFS=. read -r A B C D <<< "$IP"
    for N in $A $B $C $D; do
        if [ $((10#$N)) -gt 255 ]; then VALID=0; fi
    done
fi

if [ $VALID -eq 0 ]; then
    echo "<p>That is not a valid IP address. Nothing was changed.</p>"
    exit 0
fi

# save it, setup_all.sh and udpsender.sh read it from this file
echo "$IP" > dest_ip.txt
echo "<p>Destination IP set to <b>$IP</b></p>"

# if the streamer is already running, restart it with the new address
if pidof stream_udp_data > /dev/null; then
    killall stream_udp_data
    ./stream_udp_data "$IP" > /dev/null 2>&1 &
    echo "<p>UDP Streamer restarted.</p>"
else
    echo "<p>UDP Streamer is not running. Click Initialize PL/Radio to start it.</p>"
fi
