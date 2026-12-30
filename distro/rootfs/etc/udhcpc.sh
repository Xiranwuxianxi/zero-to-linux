#!/bin/sh
# 拿到 IP 地址之后由 udhcpc 调用，把结果设置到网卡上。
case "$1" in
deconfig)
    ip addr flush dev "$interface"
    ;;
bound|renew)
    ip addr add "$ip/$mask" dev "$interface" 2>/dev/null
    [ -n "$router" ] && ip route add default via "${router%% *}" 2>/dev/null
    : > /etc/resolv.conf
    for d in $dns; do echo "nameserver $d" >> /etc/resolv.conf; done
    ;;
esac
