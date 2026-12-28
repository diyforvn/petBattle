# Giao thức WebSocket Linh Thú — v1

Endpoint: `ws://<server>:8080/ws` · Mỗi message là 1 object JSON: `{"v":1,"t":"<loại>", ...}`.
Thêm field mới được phép (tương thích ngược); đổi nghĩa field cũ phải tăng `v`.
`data_hash` = hash 8 ký tự của `/data/*.json`; board và server phải **trùng** thì mới được ghép trận (`data_mismatch`).

## 1. Board → Server

| `t` | Field | Ghi chú |
|---|---|---|
| `hello` | `role:"board"`, `device_id` (3–32 ký tự `[\w:-]`), `fw`, `data_hash`, `pet?` (BattlePet) | Gửi ngay khi mở kết nối. Kết nối trùng `device_id` sẽ đá kết nối cũ. |
| `sync` | `pet` | Cập nhật snapshot thú (khi level/skill đổi). Server kiểm hợp lệ. |
| `queue` | `mode:"pvp"\|"training"`, `allow_bot?`, `pet?` | `training` = đấu ảo với bot ngay. `pvp` = vào hàng chờ; `allow_bot` cho phép bot lấp chỗ sau 30 s. |
| `cancel` | — | Rời hàng chờ. |
| `action` | `battle`, `slot` (0–3, hoặc −1 = Vùng Vẫy khi hết PP) | Trả lời `turn_request`. Quá 20 s server tự chọn thay (AFK). |
| `ping` | `n` | Server trả `pong`. |

## 2. Viewer (web) → Server

| `t` | Field | Ghi chú |
|---|---|---|
| `hello` | `role:"viewer"` | Nhận `welcome` + `lobby`, sau đó mọi sự kiện trận. |
| `demo` | `lvl` | Trận bot vs bot để xem thử. |
| `pair` | `a`, `b` (device_id) | Ghép tay 2 board đang rảnh (PvP). |
| `train` | `id` | Cho 1 board rảnh đấu tập với bot. |
| `ping` | `n` | |

## 3. Server → Client

| `t` | Field |
|---|---|
| `welcome` | `server_time` (epoch s), `data_hash`, `data_ok?` (board) |
| `lobby` | `boards[]`, `battles[]`, `queue`, `top[]` (cho viewer) |
| `queued` / `cancelled` | `size?` |
| `match_found` | `battle`, `mode`, `side` (0/1), `seed`, `info[2]{name,species,lvl,hp,max,status}`, `you`, `opp`, `oppName` |
| `turn_request` | `battle`, `turn`, `timeout_ms`, `pp[4]`, `hp[2]` |
| `turn_result` | `battle`, `turn`, `events[]` |
| `battle_start` | (viewer) `battle`, `mode`, `seed`, `info`, `sides[]` |
| `battle_end` | board: `battle`, `winner`, `turns`, `reward{won,xp,coins}`; viewer: `rewards[]` |
| `pong` | `n` |
| `error` | `code`, `detail?` |

Mã lỗi: `bad_version`, `bad_json`, `bad_id`, `bad_pet`, `busy`, `data_mismatch`, `bad_mode`, `bad_action`, `unknown_type`, `cannot_pair`, `cannot_train`, `internal`.

## 4. Sự kiện trận (`events[]`)

`side` luôn là **bên chịu/thực hiện** hiệu ứng (0 = thú của `side 0`, 1 = đối thủ).

| `e` | Field | Hiển thị gợi ý |
|---|---|---|
| `turn` | `n` | tiêu đề lượt |
| `use` | `side`, `skill` | attacker lao tới (pose `attack`) |
| `skip` | `side`, `why: sleep\|paralysis` | pose `sleep`/`sad` |
| `wake` | `side` | |
| `miss` | `side` (kẻ ra đòn) | chữ "TRƯỢT" bên đối thủ |
| `hit` | `side` (nạn nhân), `dmg`, `hp`, `max`, `eff` (1.6/1/0.7), `crit` | pose `hurt`, thanh HP trượt |
| `status` | `side`, `status: burn\|paralysis\|sleep` | icon trạng thái |
| `stat` | `side`, `stat`, `n`, `now` | ▲/▼ |
| `heal` | `side`, `amt`, `hp` | |
| `recoil` / `dot` | `side`, `amt`, `hp` (`dot` có `why:"burn"`) | |
| `sp` | `side`, `sp` | cập nhật thanh Nộ/Nội năng `0..100` (dùng skill tốn SP; đánh thường `slot:-2` hồi `+30 SP`, bị đánh hồi `+10 SP`) |
| `nofx` | `side` | "không có tác dụng" |
| `faint` | `side` | mờ dần |
| `end` | `winner`, `turns`, `reason: ko\|timeout` | pose `win` |

## 5. Luồng chuẩn

```
board: hello ─────────────▶ server
       ◀──────────── welcome(data_ok)
board: queue{pvp} ────────▶ (matchmaker, cửa sổ level ±8, mở rộng sau 15 s)
       ◀──────────── match_found
loop:  ◀──────────── turn_request
board: action{slot} ──────▶ (đủ 2 bên hoặc hết 20 s) → resolve
       ◀──────────── turn_result{events}     (viewer cũng nhận)
       ◀──────────── battle_end{reward}
board: áp dụng reward (xp, coins) vào PetSave, ghi NVS
```

Board **không** tự tính sát thương: chỉ phát animation theo `events`. Phần thưởng nằm trong biên do `data/balance.json` quyết định; board nên từ chối `xp` > `sessionXp(lvl)*3`.
