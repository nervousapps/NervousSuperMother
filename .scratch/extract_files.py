import json

F = ".omo/senpi-task/children/st_01a105e6/sessions/st_01a105e6/2026-10-04T07-53-12.672Z_9532ae4a-e7b5-49bc-ad87-27a649c28d72.jsonl"

with open(F) as fh:
    lines = fh.readlines()

for i, line in enumerate(lines):
    try:
        obj = json.loads(line)
        msg = obj.get("message", {})
        tool_name = msg.get("toolName", "")
        if msg.get("role") != "toolResult":
            continue
        call_id = msg.get("toolCallId", "")
        content = msg.get("content", [])
        for c in content:
            if isinstance(c, dict) and c.get("type") == "text":
                text = c.get("text", "")
                if "#ifndef SETTINGS_H" in text:
                    print(f"=== LINE {i+1}: Settings.h content (len={len(text)}) ===")
                    print(text)
                    print("=== END Settings.h ===\n")
                elif "#include <Arduino.h>" in text and "previousVolume" in text:
                    print(f"=== LINE {i+1}: main.cpp content (len={len(text)}) ===")
                    print(text)
                    print("=== END main.cpp ===\n")
    except:
        pass

print("\n\n=== Now checking grep/eval results for key patterns ===")
for i, line in enumerate(lines):
    try:
        obj = json.loads(line)
        msg = obj.get("message", {})
        if msg.get("role") != "toolResult":
            continue
        content = msg.get("content", [])
        for c in content:
            if isinstance(c, dict) and c.get("type") == "text":
                text = c.get("text", "")
                if "version = 4" in text and "constructor" in text.lower():
                    print(f"LINE {i+1}: Found version=4 reference")
                    print(text[:2000])
                    print("---")
                if "extern float player1Pan" in text or "extern float speedMin1" in text or "extern float playerVolume" in text:
                    print(f"LINE {i+1}: Found param extern grep results")
                    print(text[:2000])
                    print("---")
    except:
        pass
