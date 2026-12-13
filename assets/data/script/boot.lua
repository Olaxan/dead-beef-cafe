#!/bin/lua

print("Starting net drivers.")
await(proc.exec("shell -e '/sbin/netrx &'"))
await(proc.exec("shell -e '/sbin/nettx &'"))

print("Starting default SSH Daemon.")
await(proc.exec("shell -e '/bin/ssh &'"))

print("Boot complete!")