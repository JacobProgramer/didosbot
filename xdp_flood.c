#include <linux/bpf.h>
#include <linux/if_ether.h>
#include <linux/ip.h>
#include <linux/udp.h>
#include <bpf/bpf_helpers.h>
#include <bpf/bpf_endian.h>

#define PKT_SZ 1024
#define RATE_GB 5
#define RATE_PKT (RATE_GB*1024*1024*1024/PKT_SZ)

struct {
    __uint(type, BPF_MAP_TYPE_PERCPU_ARRAY);
    __uint(max_entries, 1);
    __type(key, __u32);
    __type(value, __u64);
} cnt SEC(".maps");

SEC("xdp")
int flood(struct xdp_md *ctx)
{
    void *data = (void *)(long)ctx->data;
    void *data_end = (void *)(long)ctx->data_end;
    __u32 key = 0;
    __u64 *c = bpf_map_lookup_elem(&cnt, &key);
    if (!c) return XDP_DROP;
    if (*c >= RATE_PKT) return XDP_PASS;
    *c += 1;
    return XDP_TX;
}
char _license[] SEC("license") = "GPL";
