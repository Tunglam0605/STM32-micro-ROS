import argparse
import csv


def main():
    parser = argparse.ArgumentParser(description='Plot a benchmark RTT CDF from sample CSV')
    parser.add_argument('samples')
    parser.add_argument('output')
    args = parser.parse_args()
    try:
        import matplotlib
        matplotlib.use('Agg')
        import matplotlib.pyplot as plt
    except ImportError:
        parser.exit(2, 'Install matplotlib in the ROS 2 environment to render PNG charts.\n')
    with open(args.samples, newline='') as file:
        values = sorted(float(row['rtt_us']) for row in csv.DictReader(file) if row['rtt_us'])
    if not values:
        parser.error('no returned samples to plot')
    figure, axis = plt.subplots()
    axis.step(values, [(index + 1) / len(values) for index in range(len(values))], where='post')
    axis.set(xlabel='Round-trip time (µs)', ylabel='Fraction of received echoes', ylim=(0, 1.02))
    axis.grid(alpha=0.3)
    figure.savefig(args.output, dpi=160, bbox_inches='tight')


if __name__ == '__main__':
    main()
