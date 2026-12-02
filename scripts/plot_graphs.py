import pandas as pd
import matplotlib.pyplot as plt
import os

# Пути к файлам
DATA_PATH = '../data/results.csv'
OUT_DIR = '../diagrams' # Или 'logs', если хочешь туда

# Создаем папку для графиков, если её нет
os.makedirs(OUT_DIR, exist_ok=True)

# Читаем данные
try:
    df = pd.read_csv(DATA_PATH)
except FileNotFoundError:
    print(f"Ошибка: Файл {DATA_PATH} не найден. Запусти сначала приложение и сделай замеры.")
    exit(1)

# Группируем по количеству сообщений и считаем среднее время
agg = df.groupby('MsgCount')['TimeMs'].mean().reset_index()

# Считаем время на одно сообщение (для второго графика)
agg['TimePerMsg'] = agg['TimeMs'] / agg['MsgCount']

print("Агрегированные данные (среднее по запускам):")
print(agg.to_string(index=False))
print()

# --- График 1: Зависимость общего времени от количества сообщений ---
plt.figure(figsize=(8, 5))
plt.plot(agg['MsgCount'], agg['TimeMs'], marker='o', linestyle='-', 
         color='#4c72b0', linewidth=2, markersize=8)

# Подписываем точки значениями
for i, row in agg.iterrows():
    plt.annotate(f"{row['TimeMs']:.2f}", 
                 (row['MsgCount'], row['TimeMs']),
                 textcoords="offset points", xytext=(0, 10), ha='center')

plt.title('Зависимость времени обработки от количества сообщений')
plt.xlabel('Количество сообщений (шт.)')
plt.ylabel('Общее время обработки (мс)')
plt.grid(True, linestyle='--', alpha=0.7)
plt.xticks(agg['MsgCount'])
plt.tight_layout()
plt.savefig(os.path.join(OUT_DIR, 'graph1_total_time.png'), dpi=300)
plt.close()
print(f"График 1 сохранен: {os.path.join(OUT_DIR, 'graph1_total_time.png')}")

# --- График 2: Среднее время на одно сообщение ---
plt.figure(figsize=(8, 5))
plt.plot(agg['MsgCount'], agg['TimePerMsg'], marker='s', linestyle='-', 
         color='#dd8452', linewidth=2, markersize=8)

# Подписываем точки значениями (в микросекундах для наглядности, если числа маленькие)
for i, row in agg.iterrows():
    plt.annotate(f"{row['TimePerMsg']*1000:.2f} мкс", 
                 (row['MsgCount'], row['TimePerMsg']),
                 textcoords="offset points", xytext=(0, 10), ha='center')

plt.title('Среднее время обработки одного сообщения')
plt.xlabel('Количество сообщений (шт.)')
plt.ylabel('Время на одно сообщение (мс)')
plt.grid(True, linestyle='--', alpha=0.7)
plt.xticks(agg['MsgCount'])
plt.tight_layout()
plt.savefig(os.path.join(OUT_DIR, 'graph2_time_per_msg.png'), dpi=300)
plt.close()
print(f"График 2 сохранен: {os.path.join(OUT_DIR, 'graph2_time_per_msg.png')}")

print("\nГотово! Графики лежат в папке diagrams.")