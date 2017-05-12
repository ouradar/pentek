#!/usr/bin/expect

spawn telnet localhost 10000
expect "Escape character is '^]'"
send "t n\n"
expect "ACK*ADU^2"
send "\035"
expect "telnet>"
send "q\n"
expect "close."
exit

