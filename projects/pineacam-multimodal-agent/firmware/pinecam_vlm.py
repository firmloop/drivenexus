import sys, json, base64
sys.path.insert(0, "/maixapp/modelbest/current/apps/map_vision_cam2")
from map_demos.config import credentials
from map_demos.vision import describe_jpeg, OCR_MODEL, MODEL

DEFAULT_PROMPT = base64.b64decode("55So5LiA5Y+l5Lit5paH6K+06K+06L+Z5byg5Zu+54mH6YeM5piv5LuA5LmI").decode()


def main():
    jpeg = open(sys.argv[1], "rb").read()
    if len(sys.argv) >= 3:
        prompt = base64.b64decode(sys.argv[2].encode("ascii")).decode("utf-8")
    else:
        prompt = DEFAULT_PROMPT
    kind = sys.argv[3] if len(sys.argv) >= 4 else "vlm"
    cred = credentials()
    model = OCR_MODEL if kind == "ocr" else MODEL
    ans = describe_jpeg(cred.api_key, jpeg, prompt, signer=cred.signer, model=model)
    print(json.dumps({"ans": ans, "kind": kind, "model": model}, ensure_ascii=False))


if __name__ == "__main__":
    main()