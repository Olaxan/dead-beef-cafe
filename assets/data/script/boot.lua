#!/bin/lua

print("Starting net drivers.")
await(proc.exec("/sbin/netrx &"))
await(proc.exec("/sbin/nettx &"))

print("Starting default SSH Daemon.")
await(proc.exec("/bin/ssh &"))

print("Boot complete!")