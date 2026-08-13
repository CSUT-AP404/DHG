import json
import requests


BASE_URL = "http://127.0.0.1:47001"
TIMEOUT = 5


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


def request_json(method, path, body=None, params=None):
    try:
        response = requests.request(
            method,
            BASE_URL + path,
            json=body,
            params=params,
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

    return None


def ping():
    request_json(
        "GET",
        "/ping"
    )


if __name__ == "__main__":
    ping()