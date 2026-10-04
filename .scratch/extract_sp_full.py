import json

F = ".omo/senpi-task/children/st_01a10600/sessions/st_01a10600/2026-10-04T08-20-33.828Z_9c5af0b6-71ad-4182-98c3-240ea6c4c238.jsonl"

with open(F) as fh:
    lines = fh.readlines()

for i, line in enumerate(lines):
    try:
        obj = json.loads(line)
        msg = obj.get("message", {})
        if msg.get("role") != "toolResult":
            continue
        tool_name = msg.get("toolName", "")
        content = msg.get("content", [])
        for c in content:
            if isinstance(c, dict) and c.get("type") == "text":
                text = c.get("text", "")
                if "#ifndef Sample_Player_h" in text:
                    print(f"=== LINE {i+1}: SamplePlayer.h content (len={len(text)}) ===")
                    print(text)
                    print("=== END ===\n")
    except:
        pass