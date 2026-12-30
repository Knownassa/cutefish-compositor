#!/usr/bin/env bash
set -euo pipefail
dest="$1"
mkdir -p "$dest"
fetch_tree() {
  local url="$1" target="$2"
  mkdir -p "$target"
  curl -fL --retry 3 "$url" | tar -xz -C "$target" --strip-components=1
}
fetch_tree https://github.com/cutefishos/icons/archive/e8cd78d458b1405aa50afa1074c360eed7d7faf5.tar.gz "$dest/icons"
fetch_tree https://github.com/cutefishos/cutefish-toolkit/archive/6c8e76b97a6916f22db1ad47e849cb8795d8ec56.tar.gz "$dest/toolkit"
fetch_tree https://github.com/cutefishos/cutefish-framework/archive/60d51bc5b8f078bdf02e86c9161fa7ba614c00c4.tar.gz "$dest/framework"
fetch_tree https://github.com/google/skia/archive/9512aca3e71f1f5b9d8148e3936b43e7213d3c91.tar.gz "$dest/toolkit/third_party/skia"
curl -fL --retry 3 'https://chrome-infra-packages.appspot.com/dl/gn/gn/linux-amd64/+/git_revision:b2afae122eeb6ce09c52d63f67dc53fc517dbdc8' -o "$dest/gn.zip"
unzip -q "$dest/gn.zip" -d "$dest/toolkit/third_party/skia/bin"
chmod +x "$dest/toolkit/third_party/skia/bin/gn"
