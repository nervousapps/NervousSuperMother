import json

F = ".omo/senpi-task/children/st_01a105e6/sessions/st_01a105e6/2026-10-04T07-53-12.672Z_9532ae4a-e7b5-49bc-ad87-27a649c28d72.jsonl"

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
                if "void applyPan" in text or "void applyReverbTime" in text or "void setSpeed1" in text or "void listDirectories" in text:
                    print(f"=== LINE {i+1}: SamplePlayer.h/EffectsProcessor.h content (len={len(text)}) ===")
                    print(text)
                    print("=== END ===\n")
    except:
        pass

print("\n\n=== Checking for EffectsProcessor.h content ===")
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
                if "void applyReverbTime" in text or "void applyReverbLevel" in text:
                    print(f"=== LINE {i+1}: EffectsProcessor content (len={len(text)}) ===")
                    print(text[:3000])
                    print("=== END ===\n")
    except:
        pass