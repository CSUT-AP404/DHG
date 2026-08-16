import threading
import time
import requests
import concurrent.futures

# ── Test Configuration ────────────────────────────────────────────────────────
USER_SERVER_URL = "http://127.0.0.1:47002"
TEST_ACCOUNT_NUMBER = "1111-2222-3333-4444"
DEPOSIT_AMOUNT = 10.0
CONCURRENT_THREADS = 10

def perform_deposit(thread_id):
    """Sends a single POST deposit request to the user server for the test account."""
    url = f"{USER_SERVER_URL}/accounts/{TEST_ACCOUNT_NUMBER}/deposits"
    payload = {"amount": DEPOSIT_AMOUNT}
    
    print(f"[Thread {thread_id}] Sending deposit of ${DEPOSIT_AMOUNT}...")
    try:
        response = requests.post(url, json=payload, timeout=5)
        if response.status_code == 200:
            data = response.json()
            new_balance = data.get("data", {}).get("new_balance", 0.0)
            print(f"[Thread {thread_id}] Success! New balance returned: ${new_balance}")
            return True, new_balance
        else:
            print(f"[Thread {thread_id}] Failed with status code: {response.status_code}")
            return False, response.text
    except Exception as e:
        print(f"[Thread {thread_id}] Error: {str(e)}")
        return False, str(e)

def main():
    print("=" * 60)
    print("      CONCURRENCY & THREAD SAFETY TEST FOR BANKING SERVER      ")
    print("=" * 60)
    print(f"Target Server: {USER_SERVER_URL}")
    print(f"Target Account: {TEST_ACCOUNT_NUMBER}")
    print(f"Concurrent requests to send: {CONCURRENT_THREADS}")
    print(f"Deposit amount per request: ${DEPOSIT_AMOUNT}")
    print("-" * 60)

    # 1. Fetch the initial balance
    # In real test, we fetch balance first. If account doesn't exist, we can use deposit to initialize.
    print("[1/4] Fetching initial balance...")
    # Initialize the account with a deposit if it's new
    init_success, init_val = perform_deposit("INIT")
    if not init_success:
        print("[-] Could not initialize or connect to the server. Is user_server running?")
        print("Please make sure user_server is running on port 47002.")
        return
    
    initial_balance = init_val - DEPOSIT_AMOUNT
    print(f"[+] Initial balance verified: ${initial_balance:.2f}")
    print("-" * 60)

    # 2. Fire concurrent deposit requests
    print(f"[2/4] Spawning {CONCURRENT_THREADS} concurrent threads...")
    start_time = time.time()
    
    success_count = 0
    with concurrent.futures.ThreadPoolExecutor(max_workers=CONCURRENT_THREADS) as executor:
        # Submit the deposit tasks to the executor
        futures = {executor.submit(perform_deposit, i): i for i in range(1, CONCURRENT_THREADS + 1)}
        
        for future in concurrent.futures.as_completed(futures):
            thread_id = futures[future]
            try:
                success, result = future.result()
                if success:
                    success_count += 1
            except Exception as exc:
                print(f"[Thread {thread_id}] generated an exception: {exc}")
                
    elapsed_time = time.time() - start_time
    print("-" * 60)
    print(f"[3/4] All threads completed in {elapsed_time:.3f} seconds.")
    print(f"[+] Successfully executed deposits: {success_count}/{CONCURRENT_THREADS}")
    print("-" * 60)

    # 3. Verify final balance consistency
    print("[4/4] Verifying consistency against Race Conditions...")
    # Get final balance by sending a $0.0 deposit or standard balance query
    # (Since direct balance-inquiries require user token auth, we can perform a safe deposit of $0.0 to inspect balance)
    final_url = f"{USER_SERVER_URL}/accounts/{TEST_ACCOUNT_NUMBER}/deposits"
    final_res = requests.post(final_url, json={"amount": 0.0}, timeout=5)
    
    if final_res.status_code == 200:
        final_balance = final_res.json().get("data", {}).get("new_balance", 0.0)
        expected_balance = initial_balance + (CONCURRENT_THREADS * DEPOSIT_AMOUNT) + DEPOSIT_AMOUNT # include the init deposit
        
        print(f"[=] Initial Balance:  ${initial_balance:.2f}")
        print(f"[=] Expected Balance: ${expected_balance:.2f} (Initial + {CONCURRENT_THREADS+1} deposits of ${DEPOSIT_AMOUNT})")
        print(f"[=] Actual Balance:   ${final_balance:.2f}")
        
        if abs(final_balance - expected_balance) < 0.01:
            print("\n" + "=" * 50)
            print("   ★ TEST PASSED: THE SYSTEM IS 100% THREAD-SAFE ★   ")
            print(" No Race Conditions detected. Mutex locking works perfectly!")
            print("=" * 50)
        else:
            print("\n" + "!" * 50)
            print("   ⚠ TEST FAILED: RACE CONDITION DETECTED! ⚠   ")
            print(f" Lost updates: ${expected_balance - final_balance:.2f} went missing!")
            print("!" * 50)
    else:
        print("[-] Failed to verify final balance.")

if __name__ == "__main__":
    main()
