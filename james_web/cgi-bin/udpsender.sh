#!/bin/bash
echo "Content-type: text/html" # Tells the browser what kind of content to expect
echo "" # An empty line. Mandatory, if it is missed the page content will not load
echo "<p><em>"
echo "running Milestone...<br>"
echo "</em></p>"
echo "<pre>"
./udpsender 192.168.0.178 10 2>&1
echo "</pre>"
echo "<p><em>All Done!</em></p>"