import json
from getpass import getpass

import requests


BASE_URL = "http://127.0.0.1:47002"
TIMEOUT = 5

user_token = None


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
    request_json(
        "GET",
        "/ping"
    )


def signup():
    national_code = input("National code: ").strip()
    password = getpass("Password: ")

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

    national_code = input("National code: ").strip()
    password = getpass("Password: ")

    payload = request_json(
        "POST",
        "/auth/login",
        {
            "national_code": national_code,
            "password": password,
        },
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

    payload = request_json(
        "DELETE",
        "/auth/session",
        auth=True,
    )

    if payload:
        user_token = None
        print("User token removed from the client.")


def print_public_menu():
    print(
        """
========== USER INTERFACE ==========
1. Ping user server
2. Sign up
3. Log in
0. Exit
"""
    )


def print_logged_in_menu():
    print(
        """
========== USER MENU ==========
1. Ping user server
2. Log out
0. Exit
"""
    )


def main():
    print("Bank System - User Client")

    while True:

        if not user_token:
            print_public_menu()

            choice = input("Choose: ").strip()

            if choice == "1":
                ping()

            elif choice == "2":
                signup()

            elif choice == "3":
                login()

            elif choice == "0":
                break

            else:
                print("Invalid choice.")

        else:
            print_logged_in_menu()

            choice = input("Choose: ").strip()

            if choice == "1":
                ping()

            elif choice == "2":
                logout()

            elif choice == "0":
                break

            else:
                print("Invalid choice.")

    print("Goodbye.")


if __name__ == "__main__":
    main()