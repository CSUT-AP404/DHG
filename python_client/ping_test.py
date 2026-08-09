import requests


USER_SERVER_URL = "http://127.0.0.1:47002"
ADMIN_SERVER_URL = "http://127.0.0.1:47001"


def test_server(name, base_url):
    try:
        response = requests.get(f"{base_url}/ping", timeout=5)

        print(f"\n{name}")
        print(f"Status code: {response.status_code}")

        if response.status_code == 200:
            print("Connection successful.")
        else:
            print("Server responded, but the request was not successful.")

        try:
            print("Response:", response.json())
        except ValueError:
            print("Response is not valid JSON:", response.text)

    except requests.exceptions.ConnectionError:
        print(f"\n{name}: Could not connect to the server.")

    except requests.exceptions.Timeout:
        print(f"\n{name}: Request timed out.")

    except requests.exceptions.RequestException as error:
        print(f"\n{name}: Request failed: {error}")


test_server("User Server", USER_SERVER_URL)
test_server("Admin Server", ADMIN_SERVER_URL)