# Manual Testing Checklist — CPMS Phase 3 (C++17 Prototype)

Run `./cpms` and verify each scenario below. All data persists across restarts inside the `data/` CSV directory.

## 1. Authentication & Security (UC1, NFR2, NFR3)
- [ ] Attempt login with wrong password → rejected with clear error message.
- [ ] Log in as Student (`20240001` / `password123`) → Student menu appears (no Admin/Officer options).
- [ ] Confirm `data/users.csv` stores hashed passwords (`salt$hash`), never plaintext.
- [ ] Stay idle for 15+ minutes (or verify automated timeout test) → session expires and returns to Guest menu.

## 2. Vehicle Registration (FR1 / UC2 / AT-01..AT-03)
- [ ] As Student `20240001`, choose **Register Vehicle** with `ABC123`, `Toyota`, `Corolla`, `White` → displays `"car is registered"`.
- [ ] Submit with an empty Plate → rejected with missing field message; nothing saved in `data/vehicles.csv`.
- [ ] Log in as Faculty `F1001` and try registering `ABC123` → displays `"duplicate plate"` with reason and next step; original owner stays `20240001`.

## 3. Permit Requests & Lifecycle (FR2–FR4 / UC3–UC7 / AT-04..AT-10)
- [ ] As Student `20240001`, request permit for `ABC123`, `Corolla`, `White` → displays `"Permit pending"`.
- [ ] Request permit for unregistered plate `XYZ999` → displays `"This car isn't registered"`.
- [ ] Request permit with mismatched color (`Black` instead of `White`) → displays `"This car isn't registered"`.
- [ ] Log in as Admin (`A001` / `admin123`), view **Pending Permits**, and approve → displays `"Permission granted"` and removes it from pending queue.
- [ ] Create another pending request, then as Admin attempt **Reject** with an empty reason → blocked, status remains `Pending`.
- [ ] Reject with reason `"Incomplete documents"` → displays `"Permission rejected"` with reason.

## 4. Parking Space Status (FR5 / UC8–UC9 / AT-11..AT-13)
- [ ] As logged-in Student, choose **View Parking Space Status** → shows `S1` (`Available`), `S2` (`Occupied`), `S3` (`Reserved`), plus `S4`–`S6`.
- [ ] As Admin, reserve `S1`, then occupy or release it → transitions update and persist in `data/spaces.csv`.

## 5. Visitor Temporary Permit (FR6 / UC10 / AT-14..AT-15)
- [ ] From Guest menu (no login required), choose **Request Visitor Temporary Permit** with complete fields → displays `"Request sent"`.
- [ ] Omit phone or plate → rejected, states the missing input, nothing saved.

## 6. Gate Access Control (FR7 / UC11–UC12 / AT-16..AT-18)
- [ ] Log in as Security Officer (`S001` / `officer123`), choose **Check Gate Entry** for approved plate `ABC123` → displays `"Allowed"` and logs entry in `data/gate_logs.csv`.
- [ ] Check a plate with `Pending` permit → displays `"Denied"` with `"permit not approved"`.
- [ ] Check an unknown plate `NOPE99` → displays `"Denied"` with `"No valid permit"`.

## 7. Violations, Fines, Payments & Appeals (FR8 / UC13–UC16 / AT-19..AT-21)
- [ ] As Security Officer, record violation for `ABC123` (`Parking in a reserved space`) → displays `"Violation recorded"`.
- [ ] Record violation with empty violation type → displays `"Missing input"`.
- [ ] Record violation for unregistered plate `NOPE99` → displays `"Vehicle not registered"`.
- [ ] As Student `20240001`, view **My Fines & Violations** → see $100.00 `Unpaid` fine.
- [ ] Pay fine using simulated mode `failed` or `timeout` → fine stays `Unpaid`; retry with `success` → fine becomes `Paid` with receipt ref.
- [ ] Submit appeal on another unpaid fine → status becomes `Under Appeal`; Admin accepts (`Cancelled`) or rejects (`Unpaid`).

## 8. Persistence Across Restart (NFR6)
- [ ] Exit the program (`0`), relaunch `./cpms`, and verify registered vehicles, permits, violations, and payments are still loaded from `data/*.csv`.
