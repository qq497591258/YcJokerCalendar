#!/usr/bin/env python3
# -*- coding: utf-8 -*-

"""离线缓存万年历数据到本地 SQLite。

功能：
- 将接口返回结果按日期区间写入 lunar_info_cache。
- 默认按 120 次/分钟频控抓取（可通过 --qpm 覆盖）。
- 支持断点续抓：默认跳过数据库已有日期，减少重复请求；可加 --force-update 覆盖已有记录。
- 支持返回失败重试。
- 默认实时输出进度日志。
"""

from __future__ import annotations

import argparse
import json
import os
import sqlite3
import time
import urllib.error
import urllib.parse
import urllib.request
from dataclasses import dataclass
from datetime import date, datetime, timedelta


DEFAULT_ENDPOINT = "https://cn.apihz.cn/api/time/getzdday.php"


def log(message: str) -> None:
    print(f"[{datetime.now().strftime('%H:%M:%S')}] {message}", flush=True)


def format_seconds(value: float) -> str:
    total = int(max(0, value))
    h = total // 3600
    m = (total % 3600) // 60
    s = total % 60
    if h > 0:
        return f"{h:d}h{m:02d}m{s:02d}s"
    return f"{m:d}m{s:02d}s"


def log_progress(prefix: str, date_key: str, stats: SyncStats, total_days: int, start_ts: float) -> None:
    elapsed = max(0.001, time.monotonic() - start_ts)
    processed = min(stats.total, total_days)
    progress = (processed / total_days * 100.0) if total_days > 0 else 100.0
    remaining = total_days - processed
    avg = elapsed / max(1, stats.total)
    eta = avg * max(0, remaining)
    speed = stats.total / elapsed
    log(
        f"{date_key} {prefix} | 进度 {processed}/{total_days} ({progress:.2f}%) "
        f"| 剩余 {format_seconds(eta)} | 速率 {speed:.2f}/条/s "
        f"| 成功={stats.written} 跳过={stats.skipped} 失败={stats.failed}"
    )


def create_schema(conn: sqlite3.Connection) -> None:
    conn.execute(
        """
        CREATE TABLE IF NOT EXISTS lunar_info_cache (
            date_key TEXT PRIMARY KEY,
            ynian TEXT NOT NULL,
            yyue TEXT NOT NULL,
            yri TEXT NOT NULL,
            nyue TEXT NOT NULL,
            nri TEXT NOT NULL,
            ganzhinian TEXT,
            ganzhiyue TEXT,
            ganzhiri TEXT,
            xingqi TEXT,
            yi TEXT,
            ji TEXT,
            jieri TEXT,
            shengxiao TEXT,
            xingzuo TEXT,
            xiangchong TEXT,
            jijie TEXT,
            nianwuxing TEXT,
            yuewuxing TEXT,
            riwuxing TEXT,
            xingxiu TEXT,
            liuyao TEXT,
            shiershen TEXT,
            rulueri TEXT,
            yisilan TEXT,
            pengzu TEXT,
            taishen TEXT,
            jieqi TEXT,
            jieqimsg TEXT,
            raw_json TEXT NOT NULL,
            fetched_at TEXT NOT NULL,
            updated_at TEXT NOT NULL
        )
        """
    )
    conn.execute(
        """
        CREATE TABLE IF NOT EXISTS lunar_sync_progress (
            sync_key TEXT PRIMARY KEY,
            next_date TEXT NOT NULL,
            total INTEGER NOT NULL DEFAULT 0,
            skipped INTEGER NOT NULL DEFAULT 0,
            written INTEGER NOT NULL DEFAULT 0,
            failed INTEGER NOT NULL DEFAULT 0,
            status TEXT NOT NULL DEFAULT 'running',
            last_error TEXT,
            updated_at TEXT NOT NULL
        )
        """
    )
    conn.commit()


def to_iso_date(value: date) -> str:
    return value.isoformat()


def to_date_key(item: dict[str, str]) -> str:
    return f"{item.get('ynian')}-{int(item.get('yyue')):02d}-{int(item.get('yri')):02d}"


def upsert_record(conn: sqlite3.Connection, item: dict[str, str], now: str) -> None:
    conn.execute(
        """
        INSERT INTO lunar_info_cache (
            date_key, ynian, yyue, yri, nyue, nri,
            ganzhinian, ganzhiyue, ganzhiri, xingqi, yi, ji, jieri, shengxiao, xingzuo,
            xiangchong, jijie, nianwuxing, yuewuxing, riwuxing, xingxiu, liuyao, shiershen,
            rulueri, yisilan, pengzu, taishen, jieqi, jieqimsg, raw_json, fetched_at, updated_at
        ) VALUES (
            :date_key, :ynian, :yyue, :yri, :nyue, :nri,
            :ganzhinian, :ganzhiyue, :ganzhiri, :xingqi, :yi, :ji, :jieri, :shengxiao, :xingzuo,
            :xiangchong, :jijie, :nianwuxing, :yuewuxing, :riwuxing, :xingxiu, :liuyao, :shiershen,
            :rulueri, :yisilan, :pengzu, :taishen, :jieqi, :jieqimsg, :raw_json, :fetched_at, :fetched_at
        )
        ON CONFLICT(date_key) DO UPDATE SET
            ynian = excluded.ynian,
            yyue = excluded.yyue,
            yri = excluded.yri,
            nyue = excluded.nyue,
            nri = excluded.nri,
            ganzhinian = excluded.ganzhinian,
            ganzhiyue = excluded.ganzhiyue,
            ganzhiri = excluded.ganzhiri,
            xingqi = excluded.xingqi,
            yi = excluded.yi,
            ji = excluded.ji,
            jieri = excluded.jieri,
            shengxiao = excluded.shengxiao,
            xingzuo = excluded.xingzuo,
            xiangchong = excluded.xiangchong,
            jijie = excluded.jijie,
            nianwuxing = excluded.nianwuxing,
            yuewuxing = excluded.yuewuxing,
            riwuxing = excluded.riwuxing,
            xingxiu = excluded.xingxiu,
            liuyao = excluded.liuyao,
            shiershen = excluded.shiershen,
            rulueri = excluded.rulueri,
            yisilan = excluded.yisilan,
            pengzu = excluded.pengzu,
            taishen = excluded.taishen,
            jieqi = excluded.jieqi,
            jieqimsg = excluded.jieqimsg,
            raw_json = excluded.raw_json,
            fetched_at = excluded.fetched_at,
            updated_at = excluded.updated_at
        """,
        {
            "date_key": to_date_key(item),
            "ynian": item.get("ynian"),
            "yyue": item.get("yyue"),
            "yri": item.get("yri"),
            "nyue": item.get("nyue"),
            "nri": item.get("nri"),
            "ganzhinian": item.get("ganzhinian"),
            "ganzhiyue": item.get("ganzhiyue"),
            "ganzhiri": item.get("ganzhiri"),
            "xingqi": item.get("xingqi"),
            "yi": item.get("yi"),
            "ji": item.get("ji"),
            "jieri": item.get("jieri"),
            "shengxiao": item.get("shengxiao"),
            "xingzuo": item.get("xingzuo"),
            "xiangchong": item.get("xiangchong"),
            "jijie": item.get("jijie"),
            "nianwuxing": item.get("nianwuxing"),
            "yuewuxing": item.get("yuewuxing"),
            "riwuxing": item.get("riwuxing"),
            "xingxiu": item.get("xingxiu"),
            "liuyao": item.get("liuyao"),
            "shiershen": item.get("shiershen"),
            "rulueri": item.get("rulueri"),
            "yisilan": item.get("yisilan"),
            "pengzu": item.get("pengzu"),
            "taishen": item.get("taishen"),
            "jieqi": item.get("jieqi"),
            "jieqimsg": item.get("jieqimsg"),
            "raw_json": json.dumps(item, ensure_ascii=False),
            "fetched_at": now,
        },
    )
    conn.commit()


def parse_yyyymmdd(raw: str) -> date:
    return datetime.strptime(raw, "%Y-%m-%d").date()


def iter_date_range(start: date, end: date):
    current = start
    step = timedelta(days=1)
    while current <= end:
        yield current
        current += step


def progress_key(endpoint: str, start: date, end: date) -> str:
    return f"{endpoint}|{start.isoformat()}|{end.isoformat()}"


def get_resume_start_date(conn: sqlite3.Connection, key: str, start: date, end: date) -> date:
    cursor = conn.execute(
        """
        SELECT next_date, status
        FROM lunar_sync_progress
        WHERE sync_key = ?
        """,
        (key,)
    )
    row = cursor.fetchone()
    if not row:
        return start

    raw_next, _ = row
    if not raw_next:
        return start

    try:
        next_date = datetime.strptime(raw_next, "%Y-%m-%d").date()
    except ValueError:
        return start

    if next_date < start:
        return start
    if next_date > end:
        return end + timedelta(days=1)
    return next_date


def save_progress(
    conn: sqlite3.Connection,
    key: str,
    next_date: str,
    total: int,
    skipped: int,
    written: int,
    failed: int,
    status: str = "running",
    last_error: str = "",
) -> None:
    conn.execute(
        """
        INSERT INTO lunar_sync_progress (
            sync_key, next_date, total, skipped, written, failed, status, last_error, updated_at
        ) VALUES (
            :sync_key, :next_date, :total, :skipped, :written, :failed, :status, :last_error, :updated_at
        )
        ON CONFLICT(sync_key) DO UPDATE SET
            next_date = excluded.next_date,
            total = excluded.total,
            skipped = excluded.skipped,
            written = excluded.written,
            failed = excluded.failed,
            status = excluded.status,
            last_error = excluded.last_error,
            updated_at = excluded.updated_at
        """,
        {
            "sync_key": key,
            "next_date": next_date,
            "total": total,
            "skipped": skipped,
            "written": written,
            "failed": failed,
            "status": status,
            "last_error": last_error,
            "updated_at": datetime.now().isoformat(timespec="seconds"),
        },
    )
    conn.commit()


def request_json(url: str, params: dict[str, str], timeout: int) -> dict[str, object]:
    query = urllib.parse.urlencode(params)
    request_url = f"{url}?{query}"
    request = urllib.request.Request(request_url)
    with urllib.request.urlopen(request, timeout=timeout) as response:
        raw = response.read().decode("utf-8", errors="ignore")
        return json.loads(raw)


@dataclass
class SyncStats:
    total: int = 0
    written: int = 0
    skipped: int = 0
    failed: int = 0


def sync_range(
    db_path: str,
    api_id: str,
    api_key: str,
    endpoint: str,
    start: date,
    end: date,
    qpm: int,
    timeout: int,
    max_retries: int,
    force_update: bool,
    resume: bool,
    log_every: int,
) -> SyncStats:
    if start > end:
        raise ValueError("起始日期不能晚于结束日期")

    os.makedirs(os.path.dirname(os.path.abspath(db_path)) or ".", exist_ok=True)
    stats = SyncStats()

    with sqlite3.connect(db_path) as conn:
        create_schema(conn)

        key = progress_key(endpoint, start, end)
        if resume and not force_update:
            resume_start = get_resume_start_date(conn, key, start, end)
            if resume_start != start:
                log(f"检测到断点续跑进度：从 {resume_start} 开始继续")
                start = resume_start
                if start > end:
                    save_progress(conn, key, to_iso_date(start), 0, 0, 0, 0, status="finished")
                    return stats

        existing = set()
        if not force_update:
            cursor = conn.execute(
                "SELECT date_key FROM lunar_info_cache WHERE date_key BETWEEN ? AND ?",
                (start.isoformat(), end.isoformat()),
            )
            existing = {row[0] for row in cursor.fetchall()}

        interval = 60.0 / float(max(1, qpm))
        next_at = time.monotonic()
        start_ts = time.monotonic()
        total_days = (end - start).days + 1
        log(f"开始同步: {start} -> {end}，共 {total_days} 天，频控 {qpm}/min，数据库 {db_path}")

        for dt in iter_date_range(start, end):
            stats.total += 1
            date_key = dt.isoformat()
            if not force_update and date_key in existing:
                stats.skipped += 1
                if stats.total % log_every == 0:
                    log_progress("跳过（数据库已有）", date_key, stats, total_days, start_ts)
            else:
                params = {
                    "id": api_id,
                    "key": api_key,
                    "nian": str(dt.year),
                    "yue": str(dt.month),
                    "ri": str(dt.day),
                }

                wait = next_at - time.monotonic()
                if wait > 0:
                    time.sleep(wait)

                for attempt in range(1, max_retries + 1):
                    try:
                        data = request_json(endpoint, params, timeout)
                        if not isinstance(data, dict):
                            raise RuntimeError("接口返回非对象格式")

                        if str(data.get("code")) == "200":
                            upsert_record(
                                conn,
                                {k: ("" if v is None else str(v)) for k, v in data.items()},
                                datetime.now().isoformat(timespec="seconds"),
                            )
                            stats.written += 1
                            if stats.total % log_every == 0:
                                log_progress("同步成功", date_key, stats, total_days, start_ts)
                            break

                        msg = str(data.get("msg", ""))
                        code = data.get("code")
                        if "频次" in msg and attempt < max_retries:
                            wait_seconds = 6 + attempt * 2
                            log(f"{date_key} 频次限制(code={code})，第 {attempt} 次重试，等待 {wait_seconds}s")
                            time.sleep(wait_seconds)
                            continue

                        log(f"{date_key} 报错 code={code} msg={msg}")
                        stats.failed += 1
                        if stats.total % log_every == 0:
                            log_progress("同步失败", date_key, stats, total_days, start_ts)
                        break
                    except (urllib.error.URLError, TimeoutError, RuntimeError, json.JSONDecodeError) as exc:
                        if attempt >= max_retries:
                            log(f"{date_key} 请求失败: {exc}")
                            stats.failed += 1
                            if stats.total % log_every == 0:
                                log_progress("重试失败", date_key, stats, total_days, start_ts)
                            break
                        backoff = 3 * attempt
                        log(f"{date_key} 请求异常({exc})，第 {attempt} 次重试，等待 {backoff}s")
                        time.sleep(backoff)

            next_at = time.monotonic() + interval
            save_progress(
                conn,
                key,
                to_iso_date(dt + timedelta(days=1)),
                stats.total,
                stats.skipped,
                stats.written,
                stats.failed,
            )
        save_progress(
            conn,
            key,
            to_iso_date(end + timedelta(days=1)),
            stats.total,
            stats.skipped,
            stats.written,
            stats.failed,
            status="finished",
        )

    return stats


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--id",
        required=True,
        help="接口盒子用户ID（必须显式传参，严禁写死到脚本或提交历史）",
    )
    parser.add_argument(
        "--key",
        required=True,
        help="接口盒子用户KEY（必须显式传参，严禁写死到脚本或提交历史）",
    )
    parser.add_argument("--db", default="ycjoker.db", help="本地 sqlite 文件路径，默认与应用主数据库一致: ycjoker.db")
    parser.add_argument(
        "--endpoint",
        default=DEFAULT_ENDPOINT,
        help=(
            "接口地址；建议使用 getzdday.php（带 nian/yue/ri 参数）"
            f"。默认 {DEFAULT_ENDPOINT}"
        ),
    )
    parser.add_argument("--start", default="2007-01-01", help="起始日期，格式 YYYY-MM-DD")
    parser.add_argument("--end", default="2026-12-31", help="结束日期，格式 YYYY-MM-DD")
    parser.add_argument("--qpm", type=int, default=120, help="每分钟最大调用次数，默认120")
    parser.add_argument("--timeout", type=int, default=20, help="每次请求超时秒数")
    parser.add_argument("--max-retries", type=int, default=6, help="失败重试次数")
    parser.add_argument("--log-every", type=int, default=1, help="每隔N条输出一次进度日志，0或负数按1处理")
    parser.add_argument("--force-update", action="store_true", help="已存在日期也重新请求并覆盖")
    parser.add_argument("--no-resume", dest="resume", action="store_false", help="关闭断点续跑，始终从 start 开始")
    parser.set_defaults(resume=True)
    args = parser.parse_args()

    start_date = parse_yyyymmdd(args.start)
    end_date = parse_yyyymmdd(args.end)

    stats = sync_range(
        db_path=args.db,
        api_id=args.id,
        api_key=args.key,
        endpoint=args.endpoint,
        start=start_date,
        end=end_date,
        qpm=args.qpm,
        timeout=args.timeout,
        max_retries=args.max_retries,
        force_update=args.force_update,
        resume=args.resume,
        log_every=max(1, args.log_every),
    )
    log(
        f"完成: total={stats.total}, written={stats.written}, "
        f"skipped={stats.skipped}, failed={stats.failed}"
    )
    return 1 if stats.failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
