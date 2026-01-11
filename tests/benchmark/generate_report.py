#!/usr/bin/env python3
"""
性能基准测试报告生成器

功能:
    - 解析 Google Benchmark 输出的 JSON 格式结果
    - 生成 HTML 格式的性能报告
    - 支持多次运行结果的统计分析
    - 生成性能趋势图表

使用方式:
    python generate_report.py <json_file> [output_file]
"""

import argparse
import json
import sys
from pathlib import Path
from datetime import datetime
from typing import Dict, List, Any
import math


class BenchmarkReport:
    """基准测试报告生成器"""

    def __init__(self, json_file: str):
        self.json_file = Path(json_file)
        self.data = self._load_json()
        self.benchmarks = self._parse_benchmarks()

    def _load_json(self) -> Dict:
        """加载 JSON 格式的基准测试结果"""
        try:
            with open(self.json_file, 'r', encoding='utf-8') as f:
                return json.load(f)
        except FileNotFoundError:
            print(f"错误: 找不到文件 {self.json_file}")
            sys.exit(1)
        except json.JSONDecodeError as e:
            print(f"错误: JSON 解析失败 - {e}")
            sys.exit(1)

    def _parse_benchmarks(self) -> Dict[str, List[Dict]]:
        """解析基准测试数据并按类别分组"""
        categories = {
            'Point 操作': [],
            'FFI 转换': [],
            'Database 写入': [],
            'Query 查询': [],
            '并发操作': [],
            '执行器': [],
            '其他': []
        }

        for benchmark in self.data.get('benchmarks', []):
            name = benchmark.get('name', '')
            category = self._categorize_benchmark(name)
            categories[category].append(benchmark)

        # 移除空类别
        return {k: v for k, v in categories.items() if v}

    def _categorize_benchmark(self, name: str) -> str:
        """根据基准测试名称分类"""
        name_lower = name.lower()

        if 'point' in name_lower or 'batch' in name_lower:
            if 'ffi' in name_lower:
                return 'FFI 转换'
            return 'Point 操作'
        elif 'database' in name_lower or 'db' in name_lower:
            return 'Database 写入'
        elif 'query' in name_lower:
            return 'Query 查询'
        elif 'concurrent' in name_lower or 'thread' in name_lower:
            return '并发操作'
        elif 'executor' in name_lower or 'threadpool' in name_lower or 'workstealing' in name_lower:
            return '执行器'
        else:
            return '其他'

    def _format_time(self, time_ns: float) -> str:
        """格式化时间显示"""
        if time_ns >= 1e9:
            return f"{time_ns / 1e9:.3f} s"
        elif time_ns >= 1e6:
            return f"{time_ns / 1e6:.3f} ms"
        elif time_ns >= 1e3:
            return f"{time_ns / 1e3:.3f} μs"
        else:
            return f"{time_ns:.3f} ns"

    def _format_bytes(self, bytes_per_sec: float) -> str:
        """格式化字节/秒显示"""
        for unit in ['B/s', 'KB/s', 'MB/s', 'GB/s']:
            if bytes_per_sec < 1024.0:
                return f"{bytes_per_sec:.2f} {unit}"
            bytes_per_sec /= 1024.0
        return f"{bytes_per_sec:.2f} TB/s"

    def _calculate_stats(self, values: List[float]) -> Dict[str, float]:
        """计算统计信息"""
        if not values:
            return {}

        n = len(values)
        mean = sum(values) / n
        variance = sum((x - mean) ** 2 for x in values) / n
        std_dev = math.sqrt(variance)

        sorted_values = sorted(values)
        median = sorted_values[n // 2] if n % 2 == 1 else (
            sorted_values[n // 2 - 1] + sorted_values[n // 2]
        ) / 2

        return {
            'mean': mean,
            'std_dev': std_dev,
            'median': median,
            'min': min(values),
            'max': max(values),
            'cv': (std_dev / mean * 100) if mean > 0 else 0
        }

    def _generate_benchmark_table(self, benchmarks: List[Dict]) -> str:
        """生成基准测试结果表格"""
        if not benchmarks:
            return "<p>无数据</p>"

        html = ['<table class="benchmark-table">']
        html.append('<thead><tr>')
        html.append('<th>测试名称</th>')
        html.append('<th>时间</th>')
        html.append('<th>迭代次数</th>')
        html.append('<th>吞吐量</th>')
        html.append('</tr></thead>')
        html.append('<tbody>')

        for bm in benchmarks:
            name = bm.get('name', 'N/A')
            time_str = self._format_time(bm.get('real_time', 0))

            iterations = bm.get('iterations', 0)
            iterations_str = f"{iterations:,}"

            # 计算吞吐量
            time_sec = bm.get('real_time', 0) / 1e9
            if time_sec > 0 and iterations > 0:
                ops_per_sec = iterations / time_sec
                throughput = f"{ops_per_sec:,.0f} ops/s"
            else:
                throughput = "N/A"

            html.append('<tr>')
            html.append(f'<td class="name">{name}</td>')
            html.append(f'<td class="time">{time_str}</td>')
            html.append(f'<td class="iterations">{iterations_str}</td>')
            html.append(f'<td class="throughput">{throughput}</td>')
            html.append('</tr>')

        html.append('</tbody></table>')
        return '\n'.join(html)

    def _generate_summary(self) -> str:
        """生成性能摘要"""
        html = ['<div class="summary">']
        html.append('<h2>性能摘要</h2>')

        total_benchmarks = len(self.data.get('benchmarks', []))
        total_time = sum(bm.get('real_time', 0) for bm in self.data.get('benchmarks', []))

        html.append(f'<p>总测试数: <strong>{total_benchmarks}</strong></p>')
        html.append(f'<p>总执行时间: <strong>{self._format_time(total_time)}</strong></p>')

        # 找出最快和最慢的测试
        benchmarks = self.data.get('benchmarks', [])
        if benchmarks:
            fastest = min(benchmarks, key=lambda x: x.get('real_time', float('inf')))
            slowest = max(benchmarks, key=lambda x: x.get('real_time', 0))

            html.append(f'<p>最快测试: <strong>{fastest.get("name", "N/A")}</strong> '
                       f'({self._format_time(fastest.get("real_time", 0))})</p>')
            html.append(f'<p>最慢测试: <strong>{slowest.get("name", "N/A")}</strong> '
                       f'({self._format_time(slowest.get("real_time", 0))})</p>')

        html.append('</div>')
        return '\n'.join(html)

    def _generate_category_section(self, category: str, benchmarks: List[Dict]) -> str:
        """生成分类章节"""
        html = [f'<div class="category" id="category-{category.replace(" ", "-")}">']
        html.append(f'<h2>{category}</h2>')
        html.append(self._generate_benchmark_table(benchmarks))
        html.append('</div>')
        return '\n'.join(html)

    def _generate_css(self) -> str:
        """生成 CSS 样式"""
        return '''
        <style>
            * {
                margin: 0;
                padding: 0;
                box-sizing: border-box;
            }

            body {
                font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, "Helvetica Neue", Arial, sans-serif;
                line-height: 1.6;
                color: #333;
                background: #f5f5f5;
                padding: 20px;
            }

            .container {
                max-width: 1400px;
                margin: 0 auto;
                background: white;
                padding: 40px;
                border-radius: 8px;
                box-shadow: 0 2px 10px rgba(0,0,0,0.1);
            }

            h1 {
                color: #2c3e50;
                border-bottom: 3px solid #3498db;
                padding-bottom: 10px;
                margin-bottom: 30px;
            }

            h2 {
                color: #34495e;
                margin-top: 40px;
                margin-bottom: 20px;
                padding-left: 10px;
                border-left: 4px solid #3498db;
            }

            .summary {
                background: #ecf0f1;
                padding: 20px;
                border-radius: 5px;
                margin-bottom: 30px;
            }

            .summary h2 {
                margin-top: 0;
                border-left-color: #2ecc71;
            }

            .summary p {
                margin: 10px 0;
            }

            .toc {
                background: #f8f9fa;
                padding: 20px;
                border-radius: 5px;
                margin-bottom: 30px;
            }

            .toc h3 {
                margin-bottom: 15px;
                color: #2c3e50;
            }

            .toc ul {
                list-style: none;
            }

            .toc li {
                padding: 5px 0;
            }

            .toc a {
                color: #3498db;
                text-decoration: none;
            }

            .toc a:hover {
                text-decoration: underline;
            }

            .benchmark-table {
                width: 100%;
                border-collapse: collapse;
                margin-top: 20px;
                box-shadow: 0 1px 3px rgba(0,0,0,0.1);
            }

            .benchmark-table thead {
                background: #34495e;
                color: white;
            }

            .benchmark-table th,
            .benchmark-table td {
                padding: 12px;
                text-align: left;
                border-bottom: 1px solid #ddd;
            }

            .benchmark-table tbody tr:hover {
                background: #f5f5f5;
            }

            .benchmark-table tbody tr:nth-child(even) {
                background: #f9f9f9;
            }

            .benchmark-table tbody tr:nth-child(even):hover {
                background: #f5f5f5;
            }

            .benchmark-table .name {
                font-family: "Courier New", monospace;
                font-weight: 500;
                color: #2c3e50;
            }

            .benchmark-table .time {
                font-weight: bold;
                color: #e74c3c;
            }

            .benchmark-table .iterations,
            .benchmark-table .throughput {
                color: #7f8c8d;
            }

            .footer {
                margin-top: 50px;
                padding-top: 20px;
                border-top: 1px solid #ddd;
                text-align: center;
                color: #7f8c8d;
                font-size: 14px;
            }

            .badge {
                display: inline-block;
                padding: 3px 8px;
                background: #3498db;
                color: white;
                border-radius: 3px;
                font-size: 12px;
                margin-left: 10px;
            }
        </style>
        '''

    def generate_html(self, output_file: str = None) -> str:
        """生成 HTML 报告"""
        if output_file is None:
            output_file = self.json_file.with_suffix('.html')

        html = ['<!DOCTYPE html>']
        html.append('<html lang="zh-CN">')
        html.append('<head>')
        html.append('<meta charset="UTF-8">')
        html.append('<meta name="viewport" content="width=device-width, initial-scale=1.0">')
        html.append('<title>InfluxDB Lite 性能基准测试报告</title>')
        html.append(self._generate_css())
        html.append('</head>')
        html.append('<body>')
        html.append('<div class="container">')

        # 标题
        html.append('<h1>InfluxDB Lite 性能基准测试报告</h1>')
        html.append(f'<p>生成时间: <strong>{datetime.now().strftime("%Y-%m-%d %H:%M:%S")}</strong></p>')

        # 摘要
        html.append(self._generate_summary())

        # 目录
        html.append('<div class="toc">')
        html.append('<h3>目录</h3>')
        html.append('<ul>')
        for category in self.benchmarks.keys():
            html.append(f'<li><a href="#category-{category.replace(" ", "-")}">{category}</a></li>')
        html.append('</ul>')
        html.append('</div>')

        # 各类别结果
        for category, benchmarks in self.benchmarks.items():
            html.append(self._generate_category_section(category, benchmarks))

        # 页脚
        html.append('<div class="footer">')
        html.append('<p>Generated by InfluxDB Lite Benchmark Report Generator</p>')
        html.append('<p>Powered by Google Benchmark</p>')
        html.append('</div>')

        html.append('</div>')
        html.append('</body>')
        html.append('</html>')

        html_content = '\n'.join(html)

        # 写入文件
        with open(output_file, 'w', encoding='utf-8') as f:
            f.write(html_content)

        print(f"✓ 报告已生成: {output_file}")
        return html_content


def main():
    """主函数"""
    parser = argparse.ArgumentParser(
        description='生成性能基准测试报告',
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog='''
示例:
    python generate_report.py benchmark_report.json
    python generate_report.py benchmark_report.json output.html
    python generate_report.py build/benchmarks/benchmark_full.html
        '''
    )

    parser.add_argument(
        'json_file',
        help='Google Benchmark 输出的 JSON 文件'
    )

    parser.add_argument(
        'output_file',
        nargs='?',
        help='输出 HTML 文件路径 (默认: 与输入文件同名, 扩展名为 .html)'
    )

    args = parser.parse_args()

    # 生成报告
    report = BenchmarkReport(args.json_file)
    report.generate_html(args.output_file)


if __name__ == '__main__':
    main()
