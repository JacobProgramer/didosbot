#!/usr/bin/env bash
set -euo pipefail
for t in filter raw mangle nat; do sudo iptables -t $t -F && sudo iptables -t $t -X; done
sudo nft flush ruleset 2>/dev/null || true
sudo systemctl stop nftables ufw 2>/dev/null || true
IF=enp0s4
sudo ip link set $IF promisc on
sudo ethtool -K $IF tso off gso off gro off tx off rx off sg off rxvlan off txvlan off ntuple off 2>/dev/null || true
RAM_KB=$(awk '/MemTotal/ {print $2}' /proc/meminfo)
WMAX=$((RAM_KB * 1024 / 2))        # połowa RAM → write buffers
RMAX=$WMAX
sudo sysctl -w net.core.rmem_max=$RMAX
sudo sysctl -w net.core.wmem_max=$WMAX
sudo sysctl -w net.core.rmem_default=$RMAX
sudo sysctl -w net.core.wmem_default=$WMAX

# 3. UDP-specific – cały dostępny obszar
sudo sysctl -w net.ipv4.udp_mem="102400 2621440 $((RAM_KB/4))"
sudo sysctl -w net.ipv4.udp_rmem_min=65536
sudo sysctl -w net.ipv4.udp_wmem_min=65536
sudo sysctl -w net.core.netdev_max_backlog=30000
sudo sysctl -w net.core.netdev_budget=60000
sudo sysctl -w net.core.netdev_budget_usecs=6000
echo 33554432 | sudo tee /proc/sys/net/core/optmem_max

# 5. Całkowicie wyłączamy wszelkie filtry / rp-filter / icmp-limit
sudo sysctl -w net.ipv4.conf.all.rp_filter=0
sudo sysctl -w net.ipv4.conf.$IF.rp_filter=0
sudo sysctl -w net.ipv4.conf.all.accept_redirects=0
sudo sysctl -w net.ipv4.conf.$IF.accept_redirects=0
sudo sysctl -w net.ipv4.conf.all.send_redirects=0
sudo sysctl -w net.ipv4.conf.$IF.send_redirects=0
sudo sysctl -w net.ipv4.icmp_echo_ignore_broadcasts=0
sudo sysctl -w net.ipv4.icmp_ignore_bogus_error_responses=1
sudo sysctl -w net.ipv4.conf.all.log_martians=0
sudo sysctl -w net.ipv4.conf.$IF.log_martians=0
sudo ip link set $IF mtu 9000
sudo sysctl -w net.ipv4.ip_no_pmtu_disc=0
sudo sysctl -w net.ipv4.conf.all.src_valid_mark=0
sudo sysctl -w net.ipv4.conf.$IF.src_valid_mark=0
CPUS=$(nproc)
MASK=$(printf "%x" $(( (1<<CPUS) - 1 )))
echo $MASK | sudo tee /sys/class/net/$IF/queues/rx-*/rps_cpus
echo 4096 | sudo tee /sys/class/net/$IF/queues/rx-*/rps_flow_cnt
sudo sysctl -w net.core.rps_sock_flow_entries=4096
sudo ip link set $IF txqueuelen 10000

sudo tc qdisc del dev $IF root 2>/dev/null || true
sudo tc qdisc add dev $IF root pfifo limit 100000
sudo sysctl -w net.ipv4.ip_local_port_range="1024 65535"
sudo sysctl -w net.core.somaxconn=65535
ulimit -n 1048576

sudo sysctl -p /etc/sysctl.d/99-gcp-udp-blast.conf

echo "GCP UDP unlocked – max possible within VPS"
