import unittest

from stm32_benchmark.statistics import EchoStats


class StatisticsTest(unittest.TestCase):
    def test_loss_duplicates_and_out_of_order(self):
        stats = EchoStats()
        for sequence in (4294967295, 0, 1, 2):
            stats.sent[sequence] = 100
        stats.receive(1, 130)
        stats.receive(4294967295, 140)
        stats.receive(1, 150)
        stats.receive(42, 160)
        row = stats.summary(16, 1000, 2000)
        self.assertEqual(row["sent"], 4)
        self.assertEqual(row["received"], 2)
        self.assertEqual(row["lost"], 2)
        self.assertEqual(row["duplicates"], 1)
        self.assertEqual(row["out_of_order"], 1)
        self.assertEqual(row["unknown"], 1)
        self.assertEqual(row["gap_sequences"], 1)
        self.assertEqual(row["rtt_p50_us"], 0.03)
        self.assertEqual(row["rtt_p99_us"], 0.04)

    def test_empty_sample(self):
        row = EchoStats().summary(4, 1000, 2000)
        self.assertEqual(row["lost"], 0)
        self.assertIsNone(row["loss_ratio"])
        self.assertIsNone(row["rtt_p50_us"])


if __name__ == '__main__':
    unittest.main()
