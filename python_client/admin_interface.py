import json
from getpass import getpass

import requests


BASE_URL = "http://127.0.0.1:47001"
TIMEOUT = 5

admin_token = None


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

    if response.status_code == 401 and auth:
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
2. Log out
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