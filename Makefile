BLOOD ?= $(shell command -v blood 2>/dev/null || echo "$(HOME)/.blood/bin/blood")
BUILD_DIR := build
BIN := $(BUILD_DIR)/ontzip
LINUX_BIN := $(BUILD_DIR)/ontzip-linux

.PHONY: all build test check lint selftest linux lib lib-test sync-codecs clean

all: build

build: sync-codecs
	@mkdir -p $(BUILD_DIR)
	$(BLOOD) build -o $(BIN)

test: sync-codecs
	$(BLOOD) test

check: sync-codecs
	$(BLOOD) check
	$(BLOOD) lint

lint: sync-codecs
	$(BLOOD) lint

selftest: build
	./$(BIN) selftest

linux:
	tools/build_linux.sh

# Native C ABI library: build/libontzip.dylib (or .so), build/libontzip.a and
# the generated headers. The C ABI lives in lib/ and is staged into a temporary
# package so build/ontzip stays byte-identical to the CLI-only build.
lib:
	tools/build_lib.sh all

lib-test: lib
	tools/libontzip_smoke.sh --no-build

# Regenerate src/codec_glue.blood from the codec modules present in the tree.
# Signal/FASTQ codec threads drop src/signal/codec.blood and src/fastq/codec.blood
# exposing encode_into(raw, mut out) / decode_into(comp, raw_len, mut out); when a
# module is absent the glue falls back to CodecError.Unsupported and auto mode
# uses DELTA/STORE instead.
sync-codecs:
	@sh -c 'set -e; \
	  sig=false; fastq=false; \
	  if [ -f src/signal/codec.blood ]; then sig=true; fi; \
	  if [ -f src/fastq/codec.blood ]; then fastq=true; fi; \
	  tmp=src/codec_glue.blood.tmp; \
	  { \
	    echo "namespace ontzip.codec_glue"; \
	    echo; \
	    echo "pub const HAS_SIGNAL: bool = $$sig"; \
	    echo "pub const HAS_FASTQ: bool = $$fastq"; \
	    echo; \
	    if [ "$$sig" = true ]; then \
	      echo "pub fn signal_encode_mode(mode: u8, raw: [u8], mut out: std.bytes.Bytes) fails { ontzip.codec.CodecError } {"; \
	      echo "    if mode == 0 {"; \
	      echo "        ontzip.signal.codec.encode_into(raw, mut out)?"; \
	      echo "    } else if mode == 1 {"; \
	      echo "        ontzip.signal.codec.encode_dwell_into(raw, mut out)?"; \
	      echo "    } else if mode == 2 {"; \
	      echo "        ontzip.signal.codec.encode_rice_into(raw, mut out)?"; \
	      echo "    } else if mode == 3 {"; \
	      echo "        ontzip.signal.codec.encode_levels_into(raw, mut out)?"; \
	      echo "    } else if mode == 4 {"; \
	      echo "        ontzip.signal.codec.encode_speed_into(raw, mut out)?"; \
	      echo "    } else if mode == 5 {"; \
	      echo "        ontzip.signal.codec.encode_speed_rice_into(raw, mut out)?"; \
	      echo "    } else if mode == 6 {"; \
	      echo "        ontzip.signal.codec.encode_edge_into(raw, mut out)?"; \
	      echo "    } else if mode == 7 {"; \
	      echo "        ontzip.signal.codec.encode_scm2_into(raw, mut out)?"; \
	      echo "    } else if mode == 8 {"; \
	      echo "        ontzip.signal.codec.encode_scm3_into(raw, mut out)?"; \
	      echo "    } else if mode == 9 {"; \
	      echo "        ontzip.signal.codec.encode_fst2_into(raw, mut out)?"; \
	      echo "    } else {"; \
	      echo "        fail .Unsupported { codec: 1 }"; \
	      echo "    }"; \
	      echo "}"; \
	      echo; \
	      echo "pub fn signal_encode_mode_hdr(mode: u8, has_header: bool, raw: [u8], mut out: std.bytes.Bytes) fails { ontzip.codec.CodecError } {"; \
	      echo "    if mode == 0 {"; \
	      echo "        ontzip.signal.codec.encode_into_hdr(raw, has_header, mut out)?"; \
	      echo "    } else if mode == 1 {"; \
	      echo "        ontzip.signal.codec.encode_dwell_into_hdr(raw, has_header, mut out)?"; \
	      echo "    } else if mode == 2 {"; \
	      echo "        ontzip.signal.codec.encode_rice_into_hdr(raw, has_header, mut out)?"; \
	      echo "    } else if mode == 3 {"; \
	      echo "        ontzip.signal.codec.encode_levels_into_hdr(raw, has_header, mut out)?"; \
	      echo "    } else if mode == 4 {"; \
	      echo "        ontzip.signal.codec.encode_speed_into_hdr(raw, has_header, mut out)?"; \
	      echo "    } else if mode == 5 {"; \
	      echo "        ontzip.signal.codec.encode_speed_rice_into_hdr(raw, has_header, mut out)?"; \
	      echo "    } else if mode == 6 {"; \
	      echo "        ontzip.signal.codec.encode_edge_into_hdr(raw, has_header, mut out)?"; \
	      echo "    } else if mode == 7 {"; \
	      echo "        ontzip.signal.codec.encode_scm2_into_hdr(raw, has_header, mut out)?"; \
	      echo "    } else if mode == 8 {"; \
	      echo "        ontzip.signal.codec.encode_scm3_into_hdr(raw, has_header, mut out)?"; \
	      echo "    } else if mode == 9 {"; \
	      echo "        ontzip.signal.codec.encode_fst2_into_hdr(raw, has_header, mut out)?"; \
	      echo "    } else {"; \
	      echo "        fail .Unsupported { codec: 1 }"; \
	      echo "    }"; \
	      echo "}"; \
	      echo; \
	      echo "pub fn signal_encode(raw: [u8], mut out: std.bytes.Bytes) fails { ontzip.codec.CodecError } {"; \
	      echo "    signal_encode_mode(0, raw, mut out)?"; \
	      echo "}"; \
	      echo; \
	      echo "pub fn signal_decode(comp: [u8], raw_len: u64, mut out: std.bytes.Bytes) needs { ontzip.signal.scm3.ScmC, ontzip.signal.scm2.Scm2C } fails { ontzip.codec.CodecError } {"; \
	      echo "    ontzip.signal.codec.decode_into(comp, raw_len, mut out)?"; \
	      echo "}"; \
	    else \
	      echo "pub fn signal_encode_mode(mode: u8, raw: [u8], mut out: std.bytes.Bytes) fails { ontzip.codec.CodecError } {"; \
	      echo "    fail .Unsupported { codec: 1 }"; \
	      echo "}"; \
	      echo; \
	      echo "pub fn signal_encode_mode_hdr(mode: u8, has_header: bool, raw: [u8], mut out: std.bytes.Bytes) fails { ontzip.codec.CodecError } {"; \
	      echo "    fail .Unsupported { codec: 1 }"; \
	      echo "}"; \
	      echo; \
	      echo "pub fn signal_encode(raw: [u8], mut out: std.bytes.Bytes) fails { ontzip.codec.CodecError } {"; \
	      echo "    fail .Unsupported { codec: 1 }"; \
	      echo "}"; \
	      echo; \
	      echo "pub fn signal_decode(comp: [u8], raw_len: u64, mut out: std.bytes.Bytes) fails { ontzip.codec.CodecError } {"; \
	      echo "    fail .Unsupported { codec: 1 }"; \
	      echo "}"; \
	    fi; \
	    echo; \
	    if [ "$$fastq" = true ]; then \
	      echo "pub fn fastq_encode(raw: [u8], mut out: std.bytes.Bytes) fails { ontzip.codec.CodecError } {"; \
	      echo "    ontzip.fastq.codec.encode_into(raw, mut out)?"; \
	      echo "}"; \
	      echo; \
	      echo "pub fn fastq_decode(comp: [u8], raw_len: u64, mut out: std.bytes.Bytes) needs { ontzip.bam.zstd.ZstdC } fails { ontzip.codec.CodecError } {"; \
	      echo "    ontzip.fastq.codec.decode_into(comp, raw_len, mut out)?"; \
	      echo "}"; \
	    else \
	      echo "pub fn fastq_encode(raw: [u8], mut out: std.bytes.Bytes) fails { ontzip.codec.CodecError } {"; \
	      echo "    fail .Unsupported { codec: 2 }"; \
	      echo "}"; \
	      echo; \
	      echo "pub fn fastq_decode(comp: [u8], raw_len: u64, mut out: std.bytes.Bytes) fails { ontzip.codec.CodecError } {"; \
	      echo "    fail .Unsupported { codec: 2 }"; \
	      echo "}"; \
	    fi; \
	  } > $$tmp; \
	  if cmp -s $$tmp src/codec_glue.blood; then rm -f $$tmp; else mv $$tmp src/codec_glue.blood; fi'

clean:
	rm -f $(BIN) $(LINUX_BIN) $(BUILD_DIR)/libontzip.dylib $(BUILD_DIR)/libontzip.so $(BUILD_DIR)/libontzip.a $(BUILD_DIR)/libontzip.generated.h $(BUILD_DIR)/libontzip.static.generated.h
	rm -rf $(BUILD_DIR)/.libpkg
