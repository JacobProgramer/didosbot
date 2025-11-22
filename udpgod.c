#include <arpa/inet.h>
#include <linux/if_packet.h>
#include <net/ethernet.h>
#include <net/if.h>
#include <netinet/in.h>
#include <netinet/ip.h>
#include <netinet/udp.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define PKT_SIZE 1500
#define DST_MAC {0x3c,0xfd,0xfe,0xaa,0xbb,0xcc}
#define SRC_MAC {0x3c,0xfd,0xfe,0x11,0x22,0x33}

typedef struct {
    int id;
    uint32_t dst_ip;
    uint16_t dst_port;
    uint64_t *ctr;
} thread_arg;

static void *blast(void *arg) {
    thread_arg *a = arg;
    uint8_t buf[PKT_SIZE] __attribute__((aligned(64)));
    memset(buf, 0x42, sizeof(buf));

    int fd = socket(AF_PACKET, SOCK_RAW, htons(ETH_P_ALL));
    if (fd < 0) { perror("socket"); exit(1); }

    const int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_PRIORITY, &one, sizeof(one));
    setsockopt(fd, SOL_SOCKET, SO_BUSY_POLL, &one, sizeof(one));

    struct sockaddr_ll sll = {0};
    sll.sll_family = AF_PACKET;
    sll.sll_ifindex = if_nametoindex("enp5s0");
    sll.sll_protocol = htons(ETH_P_ALL);

    uint8_t dst_mac[] = DST_MAC;
    uint8_t src_mac[] = SRC_MAC;

    struct {
        struct ethhdr eth;
        struct iphdr ip;
        struct udphdr udp;
        uint8_t payload[PKT_SIZE - sizeof(struct ethhdr) -
                        sizeof(struct iphdr) - sizeof(struct udphdr)];
    } __attribute__((packed)) pkt;

    memcpy(pkt.eth.h_dest, dst_mac, 6);
    memcpy(pkt.eth.h_source, src_mac, 6);
    pkt.eth.h_proto = htons(ETH_P_IP);

    pkt.ip.version = 4;
    pkt.ip.ihl = 5;
    pkt.ip.tos = 0;
    pkt.ip.tot_len = htons(sizeof(pkt.ip) + sizeof(pkt.udp) + sizeof(pkt.payload));
    pkt.ip.id = 0;
    pkt.ip.frag_off = 0;
    pkt.ip.ttl = 64;
    pkt.ip.protocol = IPPROTO_UDP;
    pkt.ip.check = 0;
    pkt.ip.saddr = 0;
    pkt.ip.daddr = a->dst_ip;

    pkt.udp.source = 0;
    pkt.udp.dest = htons(a->dst_port);
    pkt.udp.len = htons(sizeof(pkt.udp) + sizeof(pkt.payload));
    pkt.udp.check = 0;

    uint64_t local = 0;
    const int burst = 100;
    while (1) {
        for (int b = 0; b < burst; ++b) {
            ssize_t r = sendto(fd, &pkt, sizeof(pkt), 0,
                               (struct sockaddr *)&sll, sizeof(sll));
            if (r > 0) ++local;
        }
    }
    __atomic_fetch_add(a->ctr, local, __ATOMIC_RELAXED);
    return NULL;
}

int main(int c, char **v) {
    if (c != 5) {
        printf("usage: %s dst_ip dst_port seconds threads\n", v[0]);
        return 1;
    }
    uint32_t dst_ip;
    inet_pton(AF_INET, v[1], &dst_ip);
    uint16_t dst_port = atoi(v[2]);
    int seconds = atoi(v[3]);
    int threads = atoi(v[4]);

    uint64_t *ctr = calloc(1, sizeof(*ctr));

    pthread_t *t = malloc(threads * sizeof(*t));
    thread_arg *a = malloc(threads * sizeof(*a));

    for (int i = 0; i < threads; ++i) {
        a[i] = (thread_arg){.id = i, .dst_ip = dst_ip, .dst_port = dst_port, .ctr = ctr};
        pthread_create(&t[i], NULL, blast, &a[i]);
    }
    sleep(seconds);
    printf("done\n");
    return 0;
}
