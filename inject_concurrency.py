import os
import re

def inject_concurrency(filepath):
    if not os.path.exists(filepath):
        print(f"[-] File not found: {filepath}")
        return False
    
    with open(filepath, 'r', encoding='utf-8') as f:
        content = f.read()
    
    # 1. Add #include <mutex> if not present
    if "#include <mutex>" not in content:
        # Find where other includes are and insert it after the last #include
        includes = list(re.finditer(r'#include\s*[<\"].*?[>\"]', content))
        if includes:
            last_include_end = includes[-1].end()
            content = content[:last_include_end] + "\n#include <mutex>" + content[last_include_end:]
            print(f"[+] Added #include <mutex> to {filepath}")
        else:
            content = "#include <mutex>\n" + content
            print(f"[+] Added #include <mutex> to the top of {filepath}")

    # 2. Add static std::recursive_mutex g_server_mutex; if not present
    if "g_server_mutex" not in content:
        # Insert after using namespace std;
        namespace_match = re.search(r'using\s+namespace\s+std\s*;', content)
        if namespace_match:
            insert_pos = namespace_match.end()
            content = content[:insert_pos] + "\n\nstatic std::recursive_mutex g_server_mutex;" + content[insert_pos:]
            print(f"[+] Added static std::recursive_mutex g_server_mutex; to {filepath}")
        else:
            # Or insert before the first function
            content = content.replace("#include <mutex>", "#include <mutex>\n\nstatic std::recursive_mutex g_server_mutex;")
            print(f"[+] Added static std::recursive_mutex g_server_mutex; to {filepath}")

    # 3. Add ThreadPool after httplib::Server svr;
    if "new_task_queue" not in content:
        # Look for Server svr; or httplib::Server svr; or similar
        server_match = re.search(r'(httplib::)?Server\s+svr\s*(?:\([^)]*\))?\s*;', content)
        if server_match:
            insert_pos = server_match.end()
            content = content[:insert_pos] + "\n    svr.new_task_queue = []() { return new httplib::ThreadPool(12); };" + content[insert_pos:]
            print(f"[+] Added ThreadPool configuration after Server svr; in {filepath}")
        else:
            print(f"[-] Warning: Could not find Server svr; declaration in {filepath}")

    # 4. Inject lock_guard into every endpoint handler safely
    lines = content.split('\n')
    new_lines = []
    modified_count = 0
    
    for i, line in enumerate(lines):
        new_lines.append(line)
        # Check if line contains an endpoint registration
        if any(x in line for x in ["svr.Get", "svr.Post", "svr.Put", "svr.Delete", "svr.Patch"]):
            if "{" in line:
                if "lock_guard" not in line and "g_server_mutex" not in line:
                    pos = line.find('{')
                    new_lines[-1] = line[:pos+1] + "\n    std::lock_guard<std::recursive_mutex> lock(g_server_mutex);"
                    modified_count += 1
        elif line.strip() == "{" and i > 0 and any(x in lines[i-1] for x in ["svr.Get", "svr.Post", "svr.Put", "svr.Delete", "svr.Patch"]):
            if "lock_guard" not in line and "g_server_mutex" not in line:
                new_lines[-1] = "{\n    std::lock_guard<std::recursive_mutex> lock(g_server_mutex);"
                modified_count += 1

    final_content = '\n'.join(new_lines)
    
    # Clean up double injections if any
    final_content = re.sub(
        r'std::lock_guard<std::recursive_mutex> lock\(g_server_mutex\);\s*std::lock_guard<std::recursive_mutex> lock\(g_server_mutex\);',
        'std::lock_guard<std::recursive_mutex> lock(g_server_mutex);',
        final_content
    )
    
    with open(filepath, 'w', encoding='utf-8') as f:
        f.write(final_content)
    print(f"[+] Injected lock_guard into {modified_count} handlers in {filepath}")
    return True

if __name__ == "__main__":
    print("[*] Concurrency Auto-Injector Script Started")
    # Run on both files
    r1 = inject_concurrency("admin_server.cpp")
    r2 = inject_concurrency("user_server.cpp")
    if r1 or r2:
        print("[+] Concurrency injection completed successfully!")
    else:
        print("[-] No changes were needed or files not found.")
