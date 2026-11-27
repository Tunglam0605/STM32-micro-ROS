from dataclasses import dataclass, field
from math import ceil


@dataclass
class EchoStats:
    sent: dict = field(default_factory=dict)
    received: dict = field(default_factory=dict)
    duplicates: int = 0
    out_of_order: int = 0
    unknown: int = 0
    corrupted: int = 0
    first_sequence: int | None = None
    greatest_offset: int = -1

    def receive(self, sequence, received_ns):
        if sequence not in self.sent:
            self.unknown += 1
            return
        if sequence in self.received:
            self.duplicates += 1
            return
        if self.first_sequence is None:
            self.first_sequence = next(iter(self.sent))
        offset = (sequence - self.first_sequence) & 0xFFFFFFFF
        self.out_of_order += offset < self.greatest_offset
        self.greatest_offset = max(self.greatest_offset, offset)
        self.received[sequence] = received_ns

    def summary(self, payload_bytes, send_ns, observation_ns):
        latencies = sorted(self.received[key] - self.sent[key] for key in self.received)
        sent = len(self.sent)
        received = len(latencies)
        lost = sent - received
        gap_sequences = sum(
            index <= self.greatest_offset and key not in self.received
            for index, key in enumerate(self.sent)
        )

        def percentile(fraction):
            return latencies[ceil(len(latencies) * fraction) - 1] / 1000 if latencies else None

        observation_s = observation_ns / 1e9
        return {
            "sent": sent,
            "received": received,
            "lost": lost,
            "loss_ratio": lost / sent if sent else None,
            "gap_sequences": gap_sequences,
            "duplicates": self.duplicates,
            "out_of_order": self.out_of_order,
            "unknown": self.unknown,
            "corrupted": self.corrupted,
            "actual_send_hz": sent * 1e9 / send_ns,
            "echo_messages_per_s": received / observation_s,
            "echo_payload_bytes_per_s": received * payload_bytes / observation_s,
            "rtt_p50_us": percentile(0.5),
            "rtt_p95_us": percentile(0.95),
            "rtt_p99_us": percentile(0.99),
            "rtt_max_us": percentile(1),
        }
