import json
import os
import re
from getpass import getpass
from urllib.parse import quote

import requests


BASE_URL = "http://127.0.0.1:47002"
TIMEOUT = 5

user_token = None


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
    if not user_token:
        return {}
    return {"Authorization": f"Bearer {user_token}"}


def print_data(data):
    if data is None:
        return

    if isinstance(data, (dict, list)):
        print(json.dumps(data, indent=2, ensure_ascii=False))
    else:
        print(data)


def request_json(method, path, body=None, params=None, auth=False):
    global user_token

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
        print("Could not connect to the user server.")
        print("Make sure user_server is running on 127.0.0.1:47002.")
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
        user_token = None
        print("User session cleared. Please log in again.")

    return None


def ping():
    request_json("GET", "/ping")


def signup():
    national_code = input("National code: ").strip()
    password = getpass("Password: ")
    request_json(
        "POST",
        "/auth/signup",
        {"national_code": national_code, "password": password},
    )


def login():
    global user_token

    national_code = input("National code: ").strip()
    password = getpass("Password: ")

    payload = request_json(
        "POST",
        "/auth/login",
        {"national_code": national_code, "password": password},
    )

    if payload:
        data = payload.get("data") or {}
        token = data.get("token")
        if token:
            user_token = token
            print("User token stored in the client.")


def logout():
    global user_token

    if not user_token:
        print("You are not logged in.")
        return

    payload = request_json("DELETE", "/auth/session", auth=True)
    if payload:
        user_token = None


def list_branches():
    request_json("GET", "/branches")


def request_account():
    branch_id = read_int("Branch ID: ")
    request_json(
        "POST",
        "/accounts/requests",
        {"branch_id": branch_id},
        auth=True,
    )


def my_requests():
    request_json("GET", "/accounts/requests", auth=True)


def cancel_request():
    request_id = read_int("Request ID: ")
    request_json(
        "DELETE",
        f"/accounts/requests/{request_id}",
        auth=True,
    )


def activate_account():
    request_id = read_int("Request ID: ")
    account_password = getpass("New account password: ")
    request_json(
        "PATCH",
        f"/accounts/requests/{request_id}/activation",
        {"account_password": account_password},
        auth=True,
    )


def my_accounts():
    request_json("GET", "/accounts", auth=True)


def delete_account():
    account_number = path_account(input("Account number: "))
    account_password = getpass("Account password: ")
    request_json(
        "DELETE",
        f"/accounts/{account_number}",
        {"account_password": account_password},
        auth=True,
    )


def deposit():
    account_number = path_account(input("Account number: "))
    amount = read_amount()
    request_json(
        "POST",
        f"/accounts/{account_number}/deposits",
        {"amount": amount},
    )


def withdraw():
    account_number = path_account(input("Account number: "))
    amount = read_amount()
    account_password = getpass("Account password: ")
    request_json(
        "POST",
        f"/accounts/{account_number}/withdrawals",
        {"amount": amount, "account_password": account_password},
        auth=True,
    )


def card_to_card():
    from_account = normalize_account_number(input("From account: "))
    to_account = normalize_account_number(input("To account: "))
    amount = read_amount()
    account_password = getpass("Source account password: ")

    request_json(
        "POST",
        "/transfers/card-to-card",
        {
            "from_account": from_account,
            "to_account": to_account,
            "amount": amount,
            "account_password": account_password,
        },
        auth=True,
    )


def balance_inquiry():
    account_number = path_account(input("Account number: "))
    request_json(
        "POST",
        f"/accounts/{account_number}/balance-inquiries",
        auth=True,
    )


def request_otp():
    account_number = normalize_account_number(input("Account number: "))
    request_json(
        "POST",
        "/auth/otp",
        {"account_number": account_number},
        auth=True,
    )


def online_payment():
    from_account = normalize_account_number(input("From account: "))
    to_account = normalize_account_number(input("To account: "))
    amount = read_amount()
    otp = input("OTP: ").strip()

    request_json(
        "POST",
        "/payments/online",
        {
            "from_account": from_account,
            "to_account": to_account,
            "amount": amount,
            "otp": otp,
        },
        auth=True,
    )


def show_iban():
    account_number = path_account(input("Account number: "))
    request_json(
        "GET",
        f"/accounts/{account_number}/iban",
        auth=True,
    )


def paya_transfer():
    from_account = normalize_account_number(input("From account: "))
    destination_iban = input("Destination IBAN: ").strip()
    amount = read_amount()
    account_password = getpass("Source account password: ")

    request_json(
        "POST",
        "/transfers/paya",
        {
            "from_account": from_account,
            "destination_iban": destination_iban,
            "amount": amount,
            "account_password": account_password,
        },
        auth=True,
    )


def my_rank():
    request_json("GET", "/users/me/rank", auth=True)


def statement_json():
    account_number = path_account(input("Account number: "))
    request_json(
        "GET",
        f"/accounts/{account_number}/statement",
        params={"format": "json"},
        auth=True,
    )


def statement_csv():
    global user_token

    if not user_token:
        print("You must log in first.")
        return

    account_number = path_account(input("Account number: "))

    try:
        response = requests.get(
            BASE_URL + f"/accounts/{account_number}/statement",
            params={"format": "csv"},
            headers=auth_headers(),
            timeout=TIMEOUT,
        )
    except requests.exceptions.ConnectionError:
        print("Could not connect to the user server.")
        return
    except requests.exceptions.Timeout:
        print("Request timed out.")
        return
    except requests.exceptions.RequestException as error:
        print(f"Request failed: {error}")
        return

    if response.status_code == 200:
        disposition = response.headers.get("Content-Disposition", "")
        match = re.search(r'filename="?([^"]+)"?', disposition)
        filename = match.group(1) if match else "statement.csv"
        filename = os.path.basename(filename)

        with open(filename, "wb") as file:
            file.write(response.content)

        print(f"Statement saved to: {filename}")
        return

    try:
        payload = response.json()
        error = payload.get("error", {})
        print(
            f"HTTP {response.status_code} "
            f"[{error.get('code', 'UNKNOWN_ERROR')}] "
            f"{error.get('message', 'Unknown error.')}"
        )
    except ValueError:
        print(f"HTTP {response.status_code}: {response.text}")

    if response.status_code == 401:
        user_token = None
        print("User session cleared. Please log in again.")


def delete_user():
    global user_token

    password = getpass("User password: ")
    confirm = input("Delete your user permanently? Type YES: ").strip()
    if confirm != "YES":
        print("Cancelled.")
        return

    payload = request_json(
        "DELETE",
        "/users/me",
        {"password": password},
        auth=True,
    )
    if payload:
        user_token = None


def print_public_menu():
    print(
        """
========== USER INTERFACE ==========
1. Ping user server
2. Sign up
3. Log in
4. List branches
5. Deposit to an account
0. Exit
"""
    )


def print_user_menu():
    print(
        """
========== USER MENU ==========
1. Ping user server
2. List branches
3. Request account
4. My account requests
5. Cancel account request
6. Activate approved account
7. My accounts
8. Delete my account
9. Deposit
10. Withdraw
11. Card-to-card transfer
12. Balance inquiry
13. Request OTP
14. Online payment
15. Show IBAN
16. Paya transfer
17. My rank
18. Statement (JSON)
19. Statement (CSV)
20. Delete my user
21. Log out
0. Exit
"""
    )


def public_loop():
    actions = {
        "1": ping,
        "2": signup,
        "3": login,
        "4": list_branches,
        "5": deposit,
    }

    while not user_token:
        print_public_menu()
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
        "2": list_branches,
        "3": request_account,
        "4": my_requests,
        "5": cancel_request,
        "6": activate_account,
        "7": my_accounts,
        "8": delete_account,
        "9": deposit,
        "10": withdraw,
        "11": card_to_card,
        "12": balance_inquiry,
        "13": request_otp,
        "14": online_payment,
        "15": show_iban,
        "16": paya_transfer,
        "17": my_rank,
        "18": statement_json,
        "19": statement_csv,
        "20": delete_user,
        "21": logout,
    }

    while user_token:
        print_user_menu()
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
    print("Bank System - User Client")

    while True:
        if not user_token:
            if not public_loop():
                break
        else:
            if not authenticated_loop():
                break

    print("Goodbye.")


if __name__ == "__main__":
    main()
