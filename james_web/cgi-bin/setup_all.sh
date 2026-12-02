#!/bin/bash
echo "Content-type: text/html" # Tells the browser what kind of content to expect
echo "" # An empty line. Mandatory, if it is missed the page content will not load
IP=$(cat dest_ip.txt) # set from the web page
killall stream_udp_data 2>/dev/null
echo "<p><em>"
echo "loading PL...<br>"
fpgautil -b design_1_wrapper.bit.bin
devmem 0x43C00008 w 2    # set bit 1: no data into the FIFO
echo "</p></em><p>"
echo "configuring Codec...<br>"
./configure_codec.sh
echo "</p>"
echo "starting UDP Streamer Program (sending to $IP)...<br>"
./stream_udp_data "$IP" > /dev/null 2>&1 &
echo "<p><em>All Done!</em></p>"