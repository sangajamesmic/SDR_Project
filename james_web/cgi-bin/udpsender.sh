#!/bin/bash
echo "Content-type: text/html" # Tells the browser what kind of content to expect
echo "" # An empty line. Mandatory, if it is missed the page content will not load
echo "<p><em>"
IP=$(cat dest_ip.txt) # set from the web page
echo "running Milestone (sending to $IP)...<br>"
echo "</em></p>"
echo "<pre>"
./udpsender "$IP" 10 2>&1
echo "</pre>"
echo "<p><em>All Done!</em></p>"