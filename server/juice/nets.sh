#!/bin/bash
# Two closed-off networks inside WSL, for meet_test.mjs: like two homes whose routers let nothing through
case "$1" in
up)
    "$0" down
    ip link add h3relay type dummy && ip addr add 10.77.9.1/32 dev h3relay && ip link set h3relay up
    for i in 1 2; do
        ip netns add h3home$i
        ip link add h3v$i type veth peer name eth0 netns h3home$i
        ip addr add 10.77.$i.1/24 dev h3v$i && ip link set h3v$i up
        echo 0 > /proc/sys/net/ipv4/conf/h3v$i/forwarding
        ip -n h3home$i link set lo up
        ip -n h3home$i addr add 10.77.$i.2/24 dev eth0 && ip -n h3home$i link set eth0 up
        ip -n h3home$i route add default via 10.77.$i.1
    done ;;
down)
    for i in 1 2; do ip netns del h3home$i 2>/dev/null; ip link del h3v$i 2>/dev/null; done
    ip link del h3relay 2>/dev/null
    true ;;
esac
