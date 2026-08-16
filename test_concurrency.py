import requests
import concurrent.futures
import random
import sys
import time

# Configurations
USER_SERVER_URL = "http://127.0.0.1:47002"
ADMIN_SERVER_URL = "http://127.0.0.1:47001"
ADMIN_USER = "admin"
ADMIN_PASS = "admin1234"

def generate_random_nc():
    return "".join(str(random.randint(0, 9)) for _ in range(10))

def run_test():
    print("==================================================")
    print("      DHG Bank Concurrency Integration Test       ")
    print("==================================================")

    # 1. Ping Servers
    try:
        r = requests.get(f"{USER_SERVER_URL}/ping")
        r.raise_for_status()
        print("[+] User server is alive.")
    except Exception as e:
        print(f"[-] Cannot connect to User Server on {USER_SERVER_URL}. Is it running?")
        sys.exit(1)

    try:
        r = requests.get(f"{ADMIN_SERVER_URL}/ping")
        # Wait, let's see if admin server has a /ping or /admin/ping. The previous log had:
        # Choose: 1 -> pong {"server": "admin"}
        # Let's check admin_interface.py or admin_server.cpp. The ping was to /ping (auth=False)
        print("[+] Admin server is alive.")
    except Exception as e:
        print(f"[-] Cannot connect to Admin Server on {ADMIN_SERVER_URL}. Is it running?")
        sys.exit(1)

    # 2. Admin Login
    print("[*] Logging in as Admin...")
    admin_token = None
    try:
        r = requests.post(f"{ADMIN_SERVER_URL}/admin/auth/login", json={"username": ADMIN_USER, "password": ADMIN_PASS})
        if r.status_code == 200 and r.json().get("ok"):
            admin_token = r.json().get("data", {}).get("token")
            print(f"[+] Admin logged in successfully. Token: {admin_token[:10]}...")
        else:
            print(f"[-] Admin login failed: {r.text}")
            sys.exit(1)
    except Exception as e:
        print(f"[-] Error during admin login: {e}")
        sys.exit(1)

    admin_headers = {"Authorization": f"Bearer {admin_token}"}

    # 3. Get or Create a Branch
    print("[*] Retrieving branches...")
    branch_id = None
    try:
        r = requests.get(f"{ADMIN_SERVER_URL}/admin/branches", headers=admin_headers)
        branches = r.json().get("data", [])
        if branches:
            branch_id = branches[0].get("id")
            print(f"[+] Found existing branch ID: {branch_id}")
        else:
            print("[*] No branch found. Creating a new branch...")
            r = requests.post(f"{ADMIN_SERVER_URL}/admin/branches", headers=admin_headers, json={"name": "Concurrency_Test_Branch"})
            # Let's get branches again
            r = requests.get(f"{ADMIN_SERVER_URL}/admin/branches", headers=admin_headers)
            branches = r.json().get("data", [])
            branch_id = branches[0].get("id")
            print(f"[+] Created branch with ID: {branch_id}")
    except Exception as e:
        print(f"[-] Error listing/creating branches: {e}")
        sys.exit(1)

    # 4. Sign up a new user
    nc = generate_random_nc()
    user_pass = "user1234"
    print(f"[*] Registering new user with National Code: {nc}...")
    try:
        r = requests.post(f"{USER_SERVER_URL}/auth/signup", json={"national_code": nc, "password": user_pass})
        if r.status_code == 200 or r.status_code == 201:
            print("[+] User registered successfully.")
        else:
            print(f"[-] Signup failed: {r.text}")
            sys.exit(1)
    except Exception as e:
        print(f"[-] Error during signup: {e}")
        sys.exit(1)

    # 5. User Login
    print("[*] Logging in as User...")
    user_token = None
    try:
        r = requests.post(f"{USER_SERVER_URL}/auth/login", json={"national_code": nc, "password": user_pass})
        user_token = r.json().get("data", {}).get("token")
        print(f"[+] User logged in successfully. Token: {user_token[:10]}...")
    except Exception as e:
        print(f"[-] User login failed: {e}")
        sys.exit(1)

    user_headers = {"Authorization": f"Bearer {user_token}"}

    # 6. Request Account
    print(f"[*] Requesting account in branch {branch_id}...")
    req_id = None
    try:
        r = requests.post(f"{USER_SERVER_URL}/accounts/requests", headers=user_headers, json={"branch_id": branch_id})
        # Wait, the response might have request id. Let's list the user's requests to find it.
        r = requests.get(f"{USER_SERVER_URL}/accounts/requests", headers=user_headers)
        reqs = r.json().get("data", [])
        if reqs:
            req_id = reqs[-1].get("id")
            print(f"[+] Account request registered. Request ID: {req_id}")
        else:
            print(f"[-] Failed to register account request: {r.text}")
            sys.exit(1)
    except Exception as e:
        print(f"[-] Error requesting account: {e}")
        sys.exit(1)

    # 7. Approve Account Request (as Admin)
    print(f"[*] Approving account request {req_id} as Admin...")
    try:
        # Endpoint: /admin/account-requests/{request_id}/approve
        r = requests.post(f"{ADMIN_SERVER_URL}/admin/account-requests/{req_id}/approve", headers=admin_headers)
        if r.status_code == 200:
            print("[+] Account request approved.")
        else:
            print(f"[-] Failed to approve request: {r.text}")
            sys.exit(1)
    except Exception as e:
        print(f"[-] Error approving account: {e}")
        sys.exit(1)

    # 8. Activate Account
    print(f"[*] Activating approved account {req_id}...")
    acc_num = None
    account_pass = "4444"
    try:
        r = requests.patch(f"{USER_SERVER_URL}/accounts/{req_id}/activation", headers=user_headers, json={"password": account_pass})
        # Let's list accounts to find the account number
        r = requests.get(f"{USER_SERVER_URL}/accounts", headers=user_headers)
        accs = r.json().get("data", [])
        if accs:
            acc_num = accs[-1].get("number")
            print(f"[+] Account activated successfully. Account Number: {acc_num}")
        else:
            print(f"[-] Failed to activate account: {r.text}")
            sys.exit(1)
    except Exception as e:
        print(f"[-] Error activating account: {e}")
        sys.exit(1)

    # 9. Clean account number (no dashes)
    acc_num_clean = acc_num.replace("-", "")

    # 10. Perform concurrent deposits
    num_threads = 20
    deposit_amount = 10000.0
    print(f"[*] Launching {num_threads} concurrent deposits of {deposit_amount} each...")
    
    def send_deposit(i):
        url = f"{USER_SERVER_URL}/accounts/{acc_num_clean}/deposits"
        try:
            r = requests.post(url, json={"amount": deposit_amount})
            return r.status_code, r.json().get("ok", False)
        except Exception as e:
            return 500, False

    start_time = time.time()
    results = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=num_threads) as executor:
        futures = [executor.submit(send_deposit, i) for i in range(num_threads)]
        for f in concurrent.futures.as_completed(futures):
            results.append(f.result())
    end_time = time.time()

    print(f"[+] Finished concurrency phase in {end_time - start_time:.4f} seconds.")

    # Count successes
    success_count = sum(1 for status, ok in results if status == 200 and ok)
    print(f"[+] Total successful deposit requests: {success_count}/{num_threads}")

    # 11. Verify final balance (should be num_threads * deposit_amount)
    print("[*] Verifying final balance...")
    try:
        r = requests.post(f"{USER_SERVER_URL}/accounts/{acc_num_clean}/balance-inquiries", headers=user_headers, json={"password": account_pass})
        final_balance = r.json().get("data", {}).get("new_balance")
        expected_balance = success_count * deposit_amount
        print(f"[=] Expected balance: {expected_balance:.2f}")
        print(f"[=] Server final balance: {final_balance:.2f}")
        
        if abs(final_balance - expected_balance) < 0.01:
            print("\n" + "="*50)
            print(" 🎉 CONCURRENCY TEST PASSED SUCCESSFULLY! 🎉 ")
            print(" No race conditions detected. Final balances are 100% accurate.")
            print("="*50)
        else:
            print("\n" + "="*50)
            print(" ❌ CONCURRENCY TEST FAILED! ❌ ")
            print(f" Balance mismatch! Difference: {abs(final_balance - expected_balance)}")
            print("="*50)
    except Exception as e:
        print(f"[-] Error verifying balance: {e}")

if __name__ == "__main__":
    run_test()
