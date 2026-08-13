import json
from getpass import getpass
from urllib.parse import quote

import requests


BASE_URL = "http://127.0.0.1:47001"
TIMEOUT = 5

admin_token = None


def normalize_account_number(value):
    clean = value.replace("-", "").replace(" ", "").strip()

    if len(clean) == 16 and clean.isdigit():
        return (
            f"{clean[0:4]}-"
            f"{clean[4:8]}-"
            f"{clean[8:12]}-"
            f"{clean[12:16]}"
        )

    return value.strip()


def path_account(value):
    return quote(
        normalize_account_number(value),
        safe="-"
    )


def read_int(prompt):
    while True:
        value = input(prompt).strip()

        try:
            return int(value)

        except ValueError:
            print("Please enter an integer.")


def read_amount(prompt="Amount: "):
    while True:
        value = input(prompt).strip()

        try:
            return float(value)

        except ValueError:
            print("Please enter a valid number.")


def auth_headers():
    if not admin_token:
        return {}

    return {
        "Authorization": f"Bearer {admin_token}"
    }


def print_data(data):
    if data is None:
        return

    if isinstance(data, (dict, list)):
        print(
            json.dumps(
                data,
                indent=2,
                ensure_ascii=False
            )
        )

    else:
        print(data)


def request_json(
    method,
    path,
    body=None,
    params=None,
    auth=False
):
    global admin_token

    headers = auth_headers() if auth else {}

    try:
        response = requests.request(
            method,
            BASE_URL + path,
            json=body,
            params=params,
            headers=headers,
            timeout=TIMEOUT,
        )

    except requests.exceptions.ConnectionError:
        print("Could not connect to the admin server.")
        print(
            "Make sure admin_server is running "
            "on 127.0.0.1:47001."
        )
        return None

    except requests.exceptions.Timeout:
        print("Request timed out.")
        return None

    except requests.exceptions.RequestException as error:
        print(f"Request failed: {error}")
        return None

    try:
        payload = response.json()

    except ValueError:
        print(f"HTTP {response.status_code}")
        print("Server returned a non-JSON response:")
        print(response.text)
        return None

    if response.ok and payload.get("ok") is True:
        message = payload.get("message")

        if message:
            print(message)

        print_data(
            payload.get("data")
        )

        return payload

    error = payload.get(
        "error",
        {}
    )

    code = error.get(
        "code",
        "UNKNOWN_ERROR"
    )

    message = error.get(
        "message",
        "Unknown error."
    )

    print(
        f"HTTP {response.status_code} "
        f"[{code}] {message}"
    )

    if auth and code in {
        "INVALID_TOKEN",
        "SESSION_EXPIRED"
    }:
        admin_token = None

        print(
            "Admin session cleared. "
            "Please log in again."
        )

    return None


def ping():
    request_json(
        "GET",
        "/ping"
    )


def login():
    global admin_token

    username = input(
        "Admin username: "
    ).strip()

    password = getpass(
        "Password: "
    )

    payload = request_json(
        "POST",
        "/admin/auth/login",
        {
            "username": username,
            "password": password,
        },
    )

    if payload:
        data = payload.get(
            "data"
        ) or {}

        token = data.get(
            "token"
        )

        if token:
            admin_token = token

            print(
                "Admin token stored in the client."
            )


def logout():
    global admin_token

    if not admin_token:
        print(
            "You are not logged in."
        )
        return

    payload = request_json(
        "DELETE",
        "/admin/auth/session",
        auth=True,
    )

    if payload:
        admin_token = None

        print(
            "Admin token removed from the client."
        )


# -------------------------
# Branch Management
# -------------------------

def create_branch():
    name = input(
        "Branch name: "
    ).strip()

    request_json(
        "POST",
        "/admin/branches",
        {
            "name": name,
        },
        auth=True,
    )


def list_branches():
    request_json(
        "GET",
        "/admin/branches",
        auth=True,
    )


def branch_dashboard():
    branch_id = read_int(
        "Branch ID: "
    )

    request_json(
        "GET",
        f"/admin/branches/{branch_id}/dashboard",
        auth=True,
    )


# -------------------------
# Account Management
# -------------------------

def list_accounts():
    request_json(
        "GET",
        "/admin/accounts",
        auth=True,
    )


def create_account():
    branch_id = read_int(
        "Branch ID: "
    )

    national_code = input(
        "Owner national code: "
    ).strip()

    account_password = getpass(
        "Account password: "
    )

    request_json(
        "POST",
        "/admin/accounts",
        {
            "branch_id": branch_id,
            "owner_national_code": national_code,
            "account_password": account_password,
        },
        auth=True,
    )


def update_account_status():
    account_number = path_account(
        input("Account number: ")
    )

    status = input(
        "New status (ACTIVE/CLOSED): "
    ).strip().upper()

    request_json(
        "PATCH",
        f"/admin/accounts/{account_number}/status",
        {
            "status": status,
        },
        auth=True,
    )


def delete_account():
    account_number = path_account(
        input("Account number: ")
    )

    confirm = input(
        "Delete this account? Type YES: "
    ).strip()

    if confirm != "YES":
        print("Cancelled.")
        return

    request_json(
        "DELETE",
        f"/admin/accounts/{account_number}",
        auth=True,
    )


# -------------------------
# Financial Operations
# -------------------------

def deposit():
    account_number = path_account(
        input("Account number: ")
    )

    amount = read_amount()

    request_json(
        "POST",
        f"/admin/accounts/{account_number}/deposits",
        {
            "amount": amount,
        },
        auth=True,
    )


def withdraw():
    account_number = path_account(
        input("Account number: ")
    )

    amount = read_amount()

    request_json(
        "POST",
        f"/admin/accounts/{account_number}/withdrawals",
        {
            "amount": amount,
        },
        auth=True,
    )


def transfer():
    from_account = normalize_account_number(
        input("From account: ")
    )

    to_account = normalize_account_number(
        input("To account: ")
    )

    amount = read_amount()

    request_json(
        "POST",
        "/admin/transfers",
        {
            "from_account": from_account,
            "to_account": to_account,
            "amount": amount,
        },
        auth=True,
    )


def account_balance():
    account_number = path_account(
        input("Account number: ")
    )

    request_json(
        "GET",
        f"/admin/accounts/{account_number}/balance",
        auth=True,
    )


def account_transactions():
    account_number = path_account(
        input("Account number: ")
    )

    request_json(
        "GET",
        f"/admin/accounts/{account_number}/transactions",
        auth=True,
    )


# -------------------------
# Account Requests
# -------------------------

def pending_account_requests():
    branch_id = read_int(
        "Branch ID: "
    )

    request_json(
        "GET",
        f"/admin/branches/{branch_id}/account-requests",
        auth=True,
    )


def approve_account_request():
    request_id = read_int(
        "Request ID: "
    )

    request_json(
        "POST",
        f"/admin/account-requests/{request_id}/approve",
        auth=True,
    )


def reject_account_request():
    request_id = read_int(
        "Request ID: "
    )

    reason = input(
        "Rejection reason: "
    ).strip()

    request_json(
        "POST",
        f"/admin/account-requests/{request_id}/reject",
        {
            "reason": reason,
        },
        auth=True,
    )


# -------------------------
# Paya Management
# -------------------------

def list_paya_requests():
    request_json(
        "GET",
        "/admin/transfers/paya",
        auth=True,
    )


def approve_paya():
    paya_id = read_int(
        "Paya ID: "
    )

    request_json(
        "POST",
        f"/admin/transfers/paya/{paya_id}/approve",
        auth=True,
    )


def reject_paya():
    paya_id = read_int(
        "Paya ID: "
    )

    request_json(
        "POST",
        f"/admin/transfers/paya/{paya_id}/reject",
        auth=True,
    )


# -------------------------
# Fees
# -------------------------

def get_fees():
    request_json(
        "GET",
        "/admin/fees",
        auth=True,
    )


def set_fees():
    transfer_fee = read_amount(
        "Transfer fee: "
    )

    balance_inquiry_fee = read_amount(
        "Balance inquiry fee: "
    )

    request_json(
        "PUT",
        "/admin/fees",
        {
            "transfer_fee": transfer_fee,
            "balance_inquiry_fee": balance_inquiry_fee,
        },
        auth=True,
    )


# -------------------------
# Rankings
# -------------------------

def rankings():
    request_json(
        "GET",
        "/admin/rankings",
        auth=True,
    )


# -------------------------
# Menus
# -------------------------

def print_public_menu():
    print(
        """
========== ADMIN INTERFACE ==========
1. Ping admin server
2. Log in
0. Exit
"""
    )


def print_logged_in_menu():
    print(
        """
========== ADMIN MENU ==========
1. Ping admin server

--- Branches ---
2. Create branch
3. List branches
4. Branch dashboard

--- Accounts ---
5. List accounts
6. Create account directly
7. Update account status
8. Delete account

--- Banking ---
9. Deposit
10. Withdraw
11. Transfer
12. Account balance
13. Account transactions

--- Account Requests ---
14. Pending account-opening requests
15. Approve account request
16. Reject account request

--- Paya ---
17. List Paya requests
18. Approve Paya
19. Reject Paya

--- Settings ---
20. Get fees
21. Set fees
22. Rankings

23. Log out
0. Exit
"""
    )


def main():
    print(
        "Bank System - Admin Client"
    )

    while True:

        if not admin_token:
            print_public_menu()

            choice = input(
                "Choose: "
            ).strip()

            if choice == "1":
                ping()

            elif choice == "2":
                login()

            elif choice == "0":
                break

            else:
                print(
                    "Invalid choice."
                )

        else:
            print_logged_in_menu()

            choice = input(
                "Choose: "
            ).strip()

            if choice == "1":
                ping()

            elif choice == "2":
                create_branch()

            elif choice == "3":
                list_branches()

            elif choice == "4":
                branch_dashboard()

            elif choice == "5":
                list_accounts()

            elif choice == "6":
                create_account()

            elif choice == "7":
                update_account_status()

            elif choice == "8":
                delete_account()

            elif choice == "9":
                deposit()

            elif choice == "10":
                withdraw()

            elif choice == "11":
                transfer()

            elif choice == "12":
                account_balance()

            elif choice == "13":
                account_transactions()

            elif choice == "14":
                pending_account_requests()

            elif choice == "15":
                approve_account_request()

            elif choice == "16":
                reject_account_request()

            elif choice == "17":
                list_paya_requests()

            elif choice == "18":
                approve_paya()

            elif choice == "19":
                reject_paya()

            elif choice == "20":
                get_fees()

            elif choice == "21":
                set_fees()

            elif choice == "22":
                rankings()

            elif choice == "23":
                logout()

            elif choice == "0":
                break

            else:
                print(
                    "Invalid choice."
                )

    print(
        "Goodbye."
    )


if __name__ == "__main__":
    main()