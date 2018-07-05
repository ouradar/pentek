#!/usr/bin/expect
#
set dev [lindex $argv 0]
set mode [lindex $argv 1]
set outlet2 ""

if { ${dev} == "dsp" || ${dev} == "anastasia" } {
	set outlet 1
} elseif { ${dev} == "ph" } {
	set outlet 2
} elseif { ${dev} == "pv" } {
	set outlet 3
} elseif { ${dev} == "p2" } {
	set outlet 2
	set outlet2 3
} else {
	set outlet ${dev}
}

if { ${mode} == "on" } {
	set control 1
} elseif { ${mode} == "off" } {
	set control 2
} elseif { ${mode} == "cycle" } {
	set control 3
} elseif { ${mode} == "don" } {
	set control 4
} elseif { ${mode} == "doff" } {
	set control 5
} elseif { ${mode} == "dcycle" } {
	set control 6
} else {
	set control ""
}

if { ${dev} == "" ||
     ${dev} == "-h" ||
     ${dev} == "-help" || 
     ${dev} == "h" || 
     ${dev} == "help"  || 
     ${control} == ""} {
	puts ""
	puts "Usage : apc.sh <DEVICE> <MODE>\n"
	puts "   DEVICE  - dsp (anastasia)"
	puts "           - ph (PSU for H Transmitter)"
	puts "           - pv (PSU for V Transmitter)"
	puts ""
	puts "   MODE - on"
	puts "        - off"
	puts "        - cycle (reboot)"
	return 0
}

if { ${outlet2} != "" } {
	puts "DEVICE: ${dev} -> ${outlet} + ${outlet2}    MODE: ${mode} -> ${control}"
} else {
	puts "DEVICE: ${dev} -> ${outlet}    MODE: ${mode} -> ${control}"
}

# Send/Receive telnet commands to/from burne
spawn telnet apc
expect "User Name*"
send "root\r"
expect "Password*"
send "tornado9550\r"
expect "Control Console*Event Log*"
send "1\r"
expect "Device Manager*Event Log*"
send "2\r"
expect "Outlet Management*Event Log*"
send "1\r"

expect "Outlet Control*Event Log*"
send "${outlet}\r"
expect "woodstock*Event Log*"
send "1\r"
expect "Control Outlet*Event Log*"
send "${control}\r"
expect "Immediate*cancel*"
send "YES\r"
expect "continue..."
send "\r"
expect "Control Outlet*Event Log*"

# If outlet2 was specified, we are not done yet
if { ${outlet2} != "" } {
	# Go up two levels;
	send "\033\r"
	expect "$name1*Event Log*"
	send "\033\r"
	expect "Control Outlet*Event Log*"
	send "${outlet2}\r"
	expect "$name2*Event Log*"
	send "1\r"
	expect "Control Outlet*Event Log*"
	send "${control}\r"
	expect "Immediate*cancel :"
	send "YES\r"
	expect "continue..."
	send "\r"
	expect "Control Outlet*Event Log*"
}

send "\035"
expect "telnet>"
send "q\n"
expect "closed."
exit
