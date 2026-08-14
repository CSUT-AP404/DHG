import json
from getpass import getpass
from urllib.parse import quote

import requests


BASE_URL = "http://127.0.0.1:47001"
TIMEOUT = 5

admin_token = None


def normalize_account_number(value):
    """Accept 16 digits or XXXX-XXXX-XXXX-XXXX and return formatted form."""
    clean = value.replace("-", "").replace(" ", "").strip()
    if len(clean) == 16 and clean.isdigit():
        return f"{clean[0:4]}-{clean[4:8]}-{clean[8:12]}-{clean[12:16]}"
    return value.strip()


def path_account(value):
    return quote(normalize_account_number(value), safe="-")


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
    return {"Authorization": f"Bearer {admin_token}"}


def print_data(data):
    if data is None:
        return

    if isinstance(data, (dict, list)):
        print(json.dumps(data, indent=2, ensure_ascii=False))
    else:
        print(data)


def request_json(method, path, body=None, params=None, auth=True):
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
        print("Make sure admin_server is running on 127.0.0.1:47001.")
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
        print_data(payload.get("data"))
        return payload

    error = payload.get("error", {})
    code = error.get("code", "UNKNOWN_ERROR")
    message = error.get("message", "Unknown error.")
    print(f"HTTP {response.status_code} [{code}] {message}")

    if response.status_code == 401 and auth:
        admin_token = None
        print("Admin session cleared. Please log in again.")

    return None


def ping():
    request_json("GET", "/ping", auth=False)


def login():
    global admin_token

    username = input("Admin username: ").strip()
    password = getpass("Admin password: ")

    payload = request_json(
        "POST",
        "/admin/auth/login",
        {"username": username, "password": password},
        auth=False,
    )

    if payload:
        data = payload.get("data") or {}
        token = data.get("token")
        if token:
            admin_token = token
            print("Admin token stored in the client.")


def logout():
    global admin_token

    if not admin_token:
        print("You are not logged in.")
        return

    payload = request_json("DELETE", "/admin/auth/session")
    if payload:
        admin_token = None


def create_branch():
    name = input("Branch name: ").strip()
    request_json("POST", "/admin/branches", {"name": name})


def list_branches():
    request_json("GET", "/admin/branches")


def branch_dashboard():
    branch_id = read_int("Branch ID: ")
    request_json("GET", f"/admin/branches/{branch_id}/dashboard")


def list_accounts():
    request_json("GET", "/admin/accounts")


def create_account():
    branch_id = read_int("Branch ID: ")
    national_code = input("Owner national code: ").strip()
    account_password = getpass("Account password: ")

    request_json(
        "POST",
        "/admin/accounts",
        {
            "branch_id": branch_id,
            "owner_national_code": national_code,
            "account_password": account_password,
        },
    )


def update_account_status():
    account_number = path_account(input("Account number: "))
    status = input("New status (ACTIVE/CLOSED): ").strip().upper()

    request_json(
        "PATCH",
        f"/admin/accounts/{account_number}/status",
        {"status": status},
    )


def delete_account():
    account_number = path_account(input("Account number: "))
    confirm = input("Delete this account and its related transactions? Type YES: ").strip()
    if confirm != "YES":
        print("Cancelled.")
        return

    request_json("DELETE", f"/admin/accounts/{account_number}")


def deposit():
    account_number = path_account(input("Account number: "))
    amount = read_amount()

    request_json(
        "POST",
        f"/admin/accounts/{account_number}/deposits",
        {"amount": amount},
    )


def withdraw():
    account_number = path_account(input("Account number: "))
    amount = read_amount()

    request_json(
        "POST",
        f"/admin/accounts/{account_number}/withdrawals",
        {"amount": amount},
    )


def transfer():
    from_account = normalize_account_number(input("From account: "))
    to_account = normalize_account_number(input("To account: "))
    amount = read_amount()

    request_json(
        "POST",
        "/admin/transfers",
        {
            "from_account": from_account,
            "to_account": to_account,
            "amount": amount,
        },
    )


def account_balance():
    account_number = path_account(input("Account number: "))
    request_json("GET", f"/admin/accounts/{account_number}/balance")


def account_transactions():
    account_number = path_account(input("Account number: "))
    request_json("GET", f"/admin/accounts/{account_number}/transactions")


def pending_account_requests():
    branch_id = read_int("Branch ID: ")
    request_json("GET", f"/admin/branches/{branch_id}/account-requests")


def approve_account_request():
    request_id = read_int("Request ID: ")
    request_json("POST", f"/admin/account-requests/{request_id}/approve")


def reject_account_request():
    request_id = read_int("Request ID: ")
    reason = input("Rejection reason: ").strip()

    request_json(
        "POST",
        f"/admin/account-requests/{request_id}/reject",
        {"reason": reason},
    )


def list_paya_requests():
    request_json("GET", "/admin/transfers/paya")


def approve_paya():
    paya_id = read_int("Paya ID: ")
    request_json("POST", f"/admin/transfers/paya/{paya_id}/approve")


def reject_paya():
    paya_id = read_int("Paya ID: ")
    request_json("POST", f"/admin/transfers/paya/{paya_id}/reject")


def get_fees():
    request_json("GET", "/admin/fees")


def set_fees():
    transfer_fee = read_amount("Transfer fee: ")
    balance_inquiry_fee = read_amount("Balance inquiry fee: ")

    request_json(
        "PUT",
        "/admin/fees",
        {
            "transfer_fee": transfer_fee,
            "balance_inquiry_fee": balance_inquiry_fee,
        },
    )


def rankings():
    request_json("GET", "/admin/rankings")


def clear_history():
    confirm = input("Clear ALL transaction history? Type YES: ").strip()
    if confirm != "YES":
        print("Cancelled.")
        return

    request_json("DELETE", "/admin/history")


def reset_system():
    confirm = input(
        "This deletes users, accounts, branches, transactions, requests and Paya data. "
        "Type RESET to continue: "
    ).strip()

    if confirm != "RESET":
        print("Cancelled.")
        return

    request_json("POST", "/admin/system/reset")


def print_login_menu():
    print(
        """
========== ADMIN INTERFACE ==========
1. Ping admin server
2. Log in
0. Exit
"""
    )


def print_admin_menu():
    print(
        """
========== ADMIN MENU ==========
1. Ping admin server
2. Create branch
3. List branches
4. Branch dashboard
5. List accounts
6. Create account directly
7. Update account status
8. Delete account
9. Deposit
10. Withdraw
11. Transfer
12. Account balance
13. Account transactions
14. Pending account-opening requests
15. Approve account request
16. Reject account request
17. List Paya requests
18. Approve Paya
19. Reject Paya
20. Get fees
21. Set fees
22. Rankings
23. Clear transaction history
24. Reset system
25. Log out
0. Exit
"""
    )


def login_loop():
    actions = {
        "1": ping,
        "2": login,
    }

    while not admin_token:
        print_login_menu()
        choice = input("Choose: ").strip()

        if choice == "0":
            return False

        action = actions.get(choice)
        if action:
            action()
        else:
            print("Invalid choice.")

    return True


def authenticated_loop():
    actions = {
        "1": ping,
        "2": create_branch,
        "3": list_branches,
        "4": branch_dashboard,
        "5": list_accounts,
        "6": create_account,
        "7": update_account_status,
        "8": delete_account,
        "9": deposit,
        "10": withdraw,
        "11": transfer,
        "12": account_balance,
        "13": account_transactions,
        "14": pending_account_requests,
        "15": approve_account_request,
        "16": reject_account_request,
        "17": list_paya_requests,
        "18": approve_paya,
        "19": reject_paya,
        "20": get_fees,
        "21": set_fees,
        "22": rankings,
        "23": clear_history,
        "24": reset_system,
        "25": logout,
    }

    while admin_token:
        print_admin_menu()
        choice = input("Choose: ").strip()

        if choice == "0":
            return False

        action = actions.get(choice)
        if action:
            action()
        else:
            print("Invalid choice.")

    return True


def main():
    print("Bank System - Admin Client")

    while True:
        if not admin_token:
            if not login_loop():
                break
        else:
            if not authenticated_loop():
                break

    print("Goodbye.")


if __name__ == "__main__":
    main()
