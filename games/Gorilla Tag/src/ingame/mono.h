#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <type_traits>
#include <vector>

namespace mono {

struct Domain;
struct Assembly;
struct Image;
struct Class;
struct Method;
struct Field;
struct Object;
struct VTable;
struct Type;
struct Thread;
struct Sig;

bool Load(std::string& err);
bool Ready();
Domain* RootDomain();
Domain* CurrentDomain();
Thread* Attach();
void Detach(Thread* t);

Image* FindImage(const char* assembly);
Image* Corlib();
Class* FindClass(Image* image, const char* ns, const char* name);
Class* Parent(Class* c);
Class* Nested(Class* c, const char* name);
Class* ClassOf(Object* o);
Class* TypeClass(Type* t);
const char* ClassName(Class* c);
bool IsSubclass(Class* c, Class* parent);
bool IsValueType(Class* c);
Method* FindMethod(Class* c, const char* name, int args);
Method* FindMethod(Class* c, const char* name, const std::vector<std::string>& params);
Method* Virtual(Object* o, Method* m);
Field* FindField(Class* c, const char* name);
int Offset(Field* f);
bool IsStatic(Field* f);
Class* FieldOwner(Field* f);
Class* ParamClass(Method* m, int index);
Class* FieldClass(Field* f);
int ValueSize(Field* f);
int ClassSize(Class* c);
const char* FieldName(Field* f);
std::vector<Field*> Fields(Class* c);

Object* Invoke(Method* m, void* self, void** args, bool* ok = nullptr);
bool GameFaulted();
void* Unbox(Object* o);
Object* Box(Class* valueClass, void* value);
Object* TypeObject(Class* c);
Object* New(Class* c);
Object* NewString(const char* utf8);
std::string Str(Object* s);
int EnumValue(Class* enumClass, const char* name);

void StaticGet(Class* c, Field* f, void* out);
void StaticSet(Class* c, Field* f, void* in);
void SetRef(Object* o, Field* f, Object* value);

uintptr_t Pin(Object* o);
Object* Pinned(uintptr_t h);
void Unpin(uintptr_t h);
void Shutdown();

size_t Length(Object* array);
Object* At(Object* array, size_t i);
void* Data(Object* array, int elemSize);
Object* NewArray(Class* elem, size_t n);

template <class T>
T Get(Object* o, int off) {
    return *(T*)((char*)o + off);
}

template <class T>
void Put(Object* o, int off, T v) {
    static_assert(!std::is_pointer_v<T>);
    *(T*)((char*)o + off) = v;
}

template <class T>
T Result(Object* boxed, T fallback = T{}) {
    if (!boxed) return fallback;
    void* p = Unbox(boxed);
    return p ? *(T*)p : fallback;
}

}
