"""
Построение графиков по экспериментальным данным UDP Echo (вариант 23).

Читает data/results.csv, вычисляет объём и пропускную способность,
усредняет по 3 запускам, строит два графика:
  1) RTT от размера сообщения
  2) Пропускная способность от размера сообщения

Запуск:
    pip install pandas matplotlib
    python scripts/plot_graphs.py
"""

import os
import pandas as pd
import matplotlib.pyplot as plt
import numpy as np

# ---------- Пути ----------
DATA_PATH = os.path.join('..', 'tests', 'data', 'results.csv')
OUT_PATH = os.path.join('..', 'diagrams')

# ---------- Чтение ----------
df = pd.read_csv(DATA_PATH)

# ---------- Расчёт объёма и пропускной способности ----------
# bytes = size_bytes * count (полезные байты, без заголовков UDP/IP)
# throughput_kbps = bytes * 8 / (total_ms / 1000) = bytes * 8 / total_ms
df['bytes'] = df['size_bytes'] * df['count']
df['throughput_kbps'] = df.apply(
    lambda r: (r['bytes'] * 8.0) / r['total_ms'] if r['total_ms'] > 0 else 0.0,
    axis=1,
)

# ---------- Усреднение по 3 запускам ----------
agg = df.groupby(['config', 'size_bytes', 'count']).agg(
    total_ms=('total_ms', 'mean'),
    rtt_avg_ms=('rtt_avg_ms', 'mean'),
    rtt_min_ms=('rtt_min_ms', 'mean'),
    rtt_max_ms=('rtt_max_ms', 'mean'),
    echoed=('echoed', 'sum'),
    mismatch=('mismatch', 'sum'),
    timedout=('timedout', 'sum'),
    bytes=('bytes', 'first'),  # одинаково для всех запусков
    throughput_kbps=('throughput_kbps', 'mean'),
).reset_index()

# ---------- Сохранение агрегированных данных ----------
agg_path = os.path.join(OUT_PATH, 'aggregated.csv')
agg.to_csv(agg_path, index=False, float_format='%.3f')
print(f"Агрегированные данные: {agg_path}")
print(agg.to_string(index=False))
print()

# ---------- График 1: RTT от размера сообщения ----------
fig, ax = plt.subplots(figsize=(8, 5))
for count in sorted(agg['count'].unique()):
    sub = agg[agg['count'] == count].sort_values('size_bytes')
    marker = 'o' if count == 100 else 's'
    ax.plot(sub['size_bytes'], sub['rtt_avg_ms'],
            marker=marker, linewidth=2, markersize=10,
            label=f'{count} отправок')
    for _, row in sub.iterrows():
        ax.annotate(f"{row['rtt_avg_ms']:.2f}",
                    (row['size_bytes'], row['rtt_avg_ms']),
                    textcoords="offset points", xytext=(0, 10),
                    ha='center', fontsize=9)

ax.set_xlabel('Размер сообщения, Б')
ax.set_ylabel('RTT средний, мс')
ax.set_title('Зависимость RTT от размера сообщения (UDP Echo, localhost)')
ax.set_xticks(sorted(agg['size_bytes'].unique()))
ax.grid(True, alpha=0.3)
ax.legend()
fig.tight_layout()
g1 = os.path.join(OUT_PATH, 'graph1_rtt_vs_size.png')
fig.savefig(g1, dpi=150)
plt.close(fig)
print(f"График 1: {g1}")

# ---------- График 2: Пропускная способность от размера ----------
fig, ax = plt.subplots(figsize=(8, 5))
sizes = sorted(agg['size_bytes'].unique())
counts = sorted(agg['count'].unique())
x = np.arange(len(sizes))
width = 0.35

for i, count in enumerate(counts):
    sub = agg[agg['count'] == count].sort_values('size_bytes')
    offset = -width / 2 + i * width
    bars = ax.bar(x + offset, sub['throughput_kbps'], width,
                  label=f'{count} отправок')
    for bar, val in zip(bars, sub['throughput_kbps']):
        ax.text(bar.get_x() + bar.get_width() / 2,
                bar.get_height() + 100,
                f'{val:.0f}', ha='center', fontsize=9)

ax.set_xlabel('Размер сообщения, Б')
ax.set_ylabel('Пропускная способность, Кбит/с')
ax.set_title('Пропускная способность от размера сообщения (UDP Echo, localhost)')
ax.set_xticks(x)
ax.set_xticklabels([str(s) for s in sizes])
ax.grid(True, axis='y', alpha=0.3)
ax.legend()
fig.tight_layout()
g2 = os.path.join(OUT_PATH, 'graph2_throughput_vs_size.png')
fig.savefig(g2, dpi=150)
plt.close(fig)
print(f"График 2: {g2}")

print("\nГотово.")