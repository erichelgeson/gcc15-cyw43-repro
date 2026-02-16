{
  description = "Minimal GCC 15 CYW43 SPI bug reproduction";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
  };

  outputs = { self, nixpkgs }:
    let
      forAllSystems = nixpkgs.lib.genAttrs [ "x86_64-linux" "aarch64-linux" ];
    in
    {
      devShells = forAllSystems (system:
        let
          pkgs = nixpkgs.legacyPackages.${system};

          # Use the same BlueSCSI fork of pico-sdk
          pico-sdk = pkgs.fetchFromGitHub {
            owner = "bluescsi";
            repo = "pico-sdk-internal";
            rev = "v2.2.0-UltraSupport-rel1";
            fetchSubmodules = true;
            hash = "sha256-jd8wUbjcN1/c2DgVMWXJvS45w6GjUqDFoFu9kTeU4Fg=";
          };

          common = {
            packages = with pkgs; [
              cmake
              python3
              picotool
            ];
            env.PICO_SDK_PATH = "${pico-sdk}";
          };
        in
        {
          # GCC 15 (default nixpkgs) - expected to FAIL on Ultra
          default = pkgs.mkShell {
            packages = common.packages ++ [ pkgs.gcc-arm-embedded ];
            env = common.env;
            shellHook = ''
              echo "=== GCC 15 shell (expected to FAIL on Ultra) ==="
              arm-none-eabi-gcc --version | head -1
            '';
          };

          # GCC 14 - expected to PASS
          gcc14 = pkgs.mkShell {
            packages = common.packages ++ [ pkgs.gcc-arm-embedded-14 ];
            env = common.env;
            shellHook = ''
              echo "=== GCC 14 shell (expected to PASS) ==="
              arm-none-eabi-gcc --version | head -1
            '';
          };
        }
      );
    };
}
