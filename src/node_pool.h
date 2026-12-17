#ifndef NODE_POOL_H
#define NODE_POOL_H

// ===========================================================================
// NODE POOL — bộ cấp phát dùng chung cho MỌI heap dạng node
// (Fibonacci, Pairing, Hollow, Relaxed).
//
// Vì sao cần: khi so sánh hiệu năng các heap, nếu heap A dùng new/delete còn
// heap B dùng memory pool thì chênh lệch đo được một phần là do BỘ CẤP PHÁT
// chứ không phải do cấu trúc dữ liệu. Dùng chung một pool loại bỏ biến gây
// nhiễu này.
//
// Thiết kế:
//  - Cấp phát theo chunk, kích thước tăng dần (64, 128, ... tối đa 64K slot)
//    -> heap nhỏ không tốn bộ nhớ, heap lớn ít lần gọi malloc.
//  - Slot được giải phóng đưa vào free-list (LIFO) và được tái sử dụng.
//  - Mọi bộ nhớ trả về hệ thống một lần khi pool bị huỷ: heap không cần
//    duyệt cây để delete từng node.
//  - Khi build với AddressSanitizer, slot đã giải phóng bị "poison" để ASan
//    vẫn bắt được use-after-free như với new/delete.
// ===========================================================================

#include <cstddef>
#include <cstring>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>
#include <vector>

#if defined(__SANITIZE_ADDRESS__)
#define NODE_POOL_ASAN 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#define NODE_POOL_ASAN 1
#endif
#endif

#ifdef NODE_POOL_ASAN
#include <sanitizer/asan_interface.h>
#define NODE_POOL_POISON(p, n) ASAN_POISON_MEMORY_REGION((p), (n))
#define NODE_POOL_UNPOISON(p, n) ASAN_UNPOISON_MEMORY_REGION((p), (n))
#else
#define NODE_POOL_POISON(p, n) ((void)0)
#define NODE_POOL_UNPOISON(p, n) ((void)0)
#endif

template <typename T>
class NodePool {
    static_assert(std::is_trivially_destructible<T>::value,
                  "NodePool chi danh cho node trivially destructible");

    union Slot {
        Slot* next;  // khi slot đang rảnh
        alignas(T) unsigned char storage[sizeof(T)];
    };

    static constexpr std::size_t kFirstChunk = 64;
    static constexpr std::size_t kMaxChunk = 1 << 16;

    std::vector<std::unique_ptr<Slot[]>> chunks;
    std::vector<std::size_t> chunk_sizes;
    std::size_t current = 0;   // chunk đang cấp phát kiểu bump
    Slot* free_head = nullptr;
    Slot* bump = nullptr;      // slot chưa dùng lần nào trong chunk cuối
    Slot* bump_end = nullptr;
    std::size_t next_chunk = kFirstChunk;
    std::size_t live = 0;
    std::size_t peak = 0;
    std::size_t total_slots = 0;

    void grow() {
        // Sau reset(): dùng lại các chunk đã có trước khi xin thêm bộ nhớ
        if (!chunks.empty() && current + 1 < chunks.size() && bump == bump_end &&
            bump != nullptr) {
            ++current;
            bump = chunks[current].get();
            bump_end = bump + chunk_sizes[current];
            return;
        }
        std::unique_ptr<Slot[]> chunk(new Slot[next_chunk]);
        bump = chunk.get();
        bump_end = bump + next_chunk;
        total_slots += next_chunk;
        NODE_POOL_POISON(bump, next_chunk * sizeof(Slot));
        chunks.push_back(std::move(chunk));
        chunk_sizes.push_back(next_chunk);
        current = chunks.size() - 1;
        if (next_chunk < kMaxChunk) next_chunk *= 2;
    }

   public:
    NodePool() = default;
    NodePool(const NodePool&) = delete;
    NodePool& operator=(const NodePool&) = delete;

    ~NodePool() {
        // Bỏ poison trước khi trả bộ nhớ, tránh báo lỗi giả trong ASan.
        for (std::size_t i = 0; i < chunks.size(); ++i)
            NODE_POOL_UNPOISON(chunks[i].get(), chunk_sizes[i] * sizeof(Slot));
    }

    /** Giải phóng MỌI node cùng lúc nhưng giữ lại bộ nhớ để tái sử dụng (dùng
     *  khi chạy nhiều truy vấn liên tiếp). Mọi con trỏ node cũ trở nên vô hiệu. */
    void reset() {
        free_head = nullptr;
        live = 0;
        if (chunks.empty()) return;
        for (std::size_t i = 0; i < chunks.size(); ++i)
            NODE_POOL_POISON(chunks[i].get(), chunk_sizes[i] * sizeof(Slot));
        current = 0;
        bump = chunks[0].get();
        bump_end = bump + chunk_sizes[0];
    }

    template <typename... Args>
    T* create(Args&&... args) {
        Slot* s;
        if (free_head) {
            s = free_head;
            NODE_POOL_UNPOISON(s, sizeof(Slot));
            free_head = s->next;
        } else {
            if (bump == bump_end) grow();
            s = bump++;
            NODE_POOL_UNPOISON(s, sizeof(Slot));
        }
        if (++live > peak) peak = live;
        return ::new (static_cast<void*>(s->storage))
            T(std::forward<Args>(args)...);
    }

    void destroy(T* p) {
        if (!p) return;
        Slot* s = reinterpret_cast<Slot*>(p);
        s->next = free_head;
        free_head = s;
        --live;
        NODE_POOL_POISON(s, sizeof(Slot));
    }

    std::size_t live_nodes() const { return live; }
    std::size_t peak_nodes() const { return peak; }
    std::size_t capacity() const { return total_slots; }
    std::size_t bytes_reserved() const { return total_slots * sizeof(Slot); }
};

#endif  // NODE_POOL_H
