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
    clean = value.replace("-", "").replace(" ", "").strip()

    if len(clean) == 16 and clean.isdigit():
        return f"{clean[0:4]}-{clean[4:8]}-{clean[8:12]}-{clean[12:16]}"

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
    if not user_token:
        return {}

    return {
        "Authorization": f"Bearer {user_token}"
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
        print(
            "Make sure user_server is running "
            "on 127.0.0.1:47002."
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

    if response.status_code == 401 and auth:
        user_token = None

        print(
            "User session cleared. "
            "Please log in again."
        )

    return None


def ping():
    request_json(
        "GET",
        "/ping"
    )


def signup():
    national_code = input(
        "National code: "
    ).strip()

    password = getpass(
        "Password: "
    )

    request_json(
        "POST",
        "/auth/signup",
        {
            "national_code": national_code,
            "password": password,
        },
    )


def login():
    global user_token

    national_code = input(
        "National code: "
    ).strip()

    password = getpass(
        "Password: "
    )

    payload = request_json(
        "POST",
        "/auth/login",
        {
            "national_code": national_code,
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
            user_token = token

            print(
                "User token stored in the client."
            )


def logout():
    global user_token

    if not user_token:
        print("You are not logged in.")
        return

    payload = request_json(
        "DELETE",
        "/auth/session",
        auth=True,
    )

    if payload:
        user_token = None

        print(
            "User token removed from the client."
        )


def list_branches():
    request_json(
        "GET",
        "/branches",
    )


def request_account():
    branch_id = read_int(
        "Branch ID: "
    )

    request_json(
        "POST",
        "/accounts/requests",
        {
            "branch_id": branch_id,
        },
        auth=True,
    )


def my_requests():
    request_json(
        "GET",
        "/accounts/requests",
        auth=True,
    )


def cancel_request():
    request_id = read_int(
        "Request ID: "
    )

    request_json(
        "DELETE",
        f"/accounts/requests/{request_id}",
        auth=True,
    )


def activate_account():
    request_id = read_int(
        "Request ID: "
    )

    account_password = getpass(
        "New account password: "
    )

    request_json(
        "PATCH",
        f"/accounts/requests/{request_id}/activation",
        {
            "account_password": account_password,
        },
        auth=True,
    )


def my_accounts():
    request_json(
        "GET",
        "/accounts",
        auth=True,
    )


def delete_account():
    account_number = input(
        "Account number: "
    )

    account_number = path_account(
        account_number
    )

    account_password = getpass(
        "Account password: "
    )

    request_json(
        "DELETE",
        f"/accounts/{account_number}",
        {
            "account_password": account_password,
        },
        auth=True,
    )


def deposit():
    account_number = input(
        "Account number: "
    )

    account_number = path_account(
        account_number
    )

    amount = read_amount()

    request_json(
        "POST",
        f"/accounts/{account_number}/deposits",
        {
            "amount": amount,
        },
    )


def withdraw():
    account_number = input(
        "Account number: "
    )

    account_number = path_account(
        account_number
    )

    amount = read_amount()

    account_password = getpass(
        "Account password: "
    )

    request_json(
        "POST",
        f"/accounts/{account_number}/withdrawals",
        {
            "amount": amount,
            "account_password": account_password,
        },
        auth=True,
    )


def card_to_card():
    from_account = normalize_account_number(
        input("From account: ")
    )

    to_account = normalize_account_number(
        input("To account: ")
    )

    amount = read_amount()

    account_password = getpass(
        "Source account password: "
    )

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
    account_number = input(
        "Account number: "
    )

    account_number = path_account(
        account_number
    )

    request_json(
        "POST",
        f"/accounts/{account_number}/balance-inquiries",
        auth=True,
    )


def request_otp():
    account_number = normalize_account_number(
        input("Account number: ")
    )

    request_json(
        "POST",
        "/auth/otp",
        {
            "account_number": account_number,
        },
        auth=True,
    )


def online_payment():
    from_account = normalize_account_number(
        input("From account: ")
    )

    to_account = normalize_account_number(
        input("To account: ")
    )

    amount = read_amount()

    otp = input(
        "OTP: "
    ).strip()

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
    account_number = input(
        "Account number: "
    )

    account_number = path_account(
        account_number
    )

    request_json(
        "GET",
        f"/accounts/{account_number}/iban",
        auth=True,
    )


def paya_transfer():
    from_account = normalize_account_number(
        input("From account: ")
    )

    destination_iban = input(
        "Destination IBAN: "
    ).strip()

    amount = read_amount()

    account_password = getpass(
        "Source account password: "
    )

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
    request_json(
        "GET",
        "/users/me/rank",
        auth=True,
    )


def statement_json():
    account_number = input(
        "Account number: "
    )

    account_number = path_account(
        account_number
    )

    request_json(
        "GET",
        f"/accounts/{account_number}/statement",
        params={
            "format": "json"
        },
        auth=True,
    )


def statement_csv():
    global user_token

    if not user_token:
        print(
            "You must log in first."
        )
        return

    account_number = input(
        "Account number: "
    )

    account_number = path_account(
        account_number
    )

    try:
        response = requests.get(
            BASE_URL
            + f"/accounts/{account_number}/statement",
            params={
                "format": "csv"
            },
            headers=auth_headers(),
            timeout=TIMEOUT,
        )

    except requests.exceptions.ConnectionError:
        print(
            "Could not connect to the user server."
        )
        return

    except requests.exceptions.Timeout:
        print(
            "Request timed out."
        )
        return

    except requests.exceptions.RequestException as error:
        print(
            f"Request failed: {error}"
        )
        return

    if response.status_code == 200:
        disposition = response.headers.get(
            "Content-Disposition",
            ""
        )

        match = re.search(
            r'filename="?([^"]+)"?',
            disposition
        )

        if match:
            filename = match.group(1)

        else:
            filename = "statement.csv"

        filename = os.path.basename(
            filename
        )

        with open(
            filename,
            "wb"
        ) as file:
            file.write(
                response.content
            )

        print(
            f"Statement saved to: {filename}"
        )

        return

    try:
        payload = response.json()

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

    except ValueError:
        print(
            f"HTTP {response.status_code}: "
            f"{response.text}"
        )

    if response.status_code == 401:
        user_token = None

        print(
            "User session cleared. "
            "Please log in again."
        )


def delete_user():
    global user_token

    password = getpass(
        "User password: "
    )

    confirm = input(
        "Delete your user permanently? Type YES: "
    ).strip()

    if confirm != "YES":
        print("Cancelled.")
        return

    payload = request_json(
        "DELETE",
        "/users/me",
        {
            "password": password,
        },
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
5. Deposit
0. Exit
"""
    )


def print_logged_in_menu():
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


def main():
    print(
        "Bank System - User Client"
    )

    while True:

        if not user_token:
            print_public_menu()

            choice = input(
                "Choose: "
            ).strip()

            if choice == "1":
                ping()

            elif choice == "2":
                signup()

            elif choice == "3":
                login()

            elif choice == "4":
                list_branches()

            elif choice == "5":
                deposit()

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
                list_branches()

            elif choice == "3":
                request_account()

            elif choice == "4":
                my_requests()

            elif choice == "5":
                cancel_request()

            elif choice == "6":
                activate_account()

            elif choice == "7":
                my_accounts()

            elif choice == "8":
                delete_account()

            elif choice == "9":
                deposit()

            elif choice == "10":
                withdraw()

            elif choice == "11":
                card_to_card()

            elif choice == "12":
                balance_inquiry()

            elif choice == "13":
                request_otp()

            elif choice == "14":
                online_payment()

            elif choice == "15":
                show_iban()

            elif choice == "16":
                paya_transfer()

            elif choice == "17":
                my_rank()

            elif choice == "18":
                statement_json()

            elif choice == "19":
                statement_csv()

            elif choice == "20":
                delete_user()

            elif choice == "21":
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