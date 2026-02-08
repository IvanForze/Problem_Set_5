import pandas as pd
import matplotlib.pyplot as plt
import numpy as np

def plot_hll_results():
    try:
        df = pd.read_csv("hll_optimized_data.csv")
    except FileNotFoundError:
        print("Ошибка: Файл 'hll_optimized_data.csv' не найден. Сначала запустите C++ программу.")
        return
    stats = df.groupby("Step").agg({
        "Exact": "mean",
        "Estimated": ["mean", "std"]
    })
    
    stats.columns = ['Exact_Mean', 'Est_Mean', 'Est_Std']
    stats = stats.reset_index()
    
    x = stats["Step"]
    
    run0 = df[df["RunID"] == 0]
    
    plt.figure(figsize=(10, 6))
    plt.plot(run0["Step"], run0["Exact"], label="Точное значение (Ft)", color="green", linewidth=2)
    plt.plot(run0["Step"], run0["Estimated"], label="Оценка HLL (Nt)", color="blue", linestyle="--", marker="o")
    
    plt.title("График №1: Сравнение оценки и факта (один прогон C++)")
    plt.xlabel("Количество элементов в потоке")
    plt.ylabel("Количество уникальных")
    plt.legend()
    plt.grid(True, alpha=0.3)
    plt.savefig("graph1_comparison_optimized.png")
    print("Сохранен graph1_comparison_optimized.png")
    plt.figure(figsize=(10, 6))
    plt.plot(x, stats["Est_Mean"], label="Средняя оценка E(Nt)", color="red", linewidth=2)
    plt.plot(x, stats["Exact_Mean"], label="Истинное кол-во", color="black", linestyle="--", alpha=0.7)
    plt.fill_between(x, 
                     stats["Est_Mean"] - stats["Est_Std"], 
                     stats["Est_Mean"] + stats["Est_Std"], 
                     color="red", alpha=0.2, label="Область неопределенности (±σ)")

    plt.title("График №2: Статистическая точность алгоритма")
    plt.xlabel("Количество элементов в потоке")
    plt.ylabel("Оценка кардинальности")
    plt.legend()
    plt.grid(True, alpha=0.3)
    plt.savefig("graph2_stats_optimized.png")
    print("Сохранен graph2_stats_optimized.png")
    
    plt.show()

if __name__ == "__main__":
    plot_hll_results()
