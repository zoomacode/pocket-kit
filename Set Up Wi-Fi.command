#!/bin/zsh
set -eu
cd "${0:A:h}"

print 'Pocket Kit  /  Wi-Fi setup'
print 'Connect the Core2 over USB. Setup restarts it and clears running timers.'
print 'Use a password-protected 2.4 GHz network with internet access.'
print 'The password stays hidden as you type. The Core2 stores it in unencrypted flash.'
print
make -s wifi
print
print 'Open Markets on the Core2. When Saved disappears, the quotes have refreshed.'
print 'To change networks, run this setup again.'
