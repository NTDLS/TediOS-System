////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SCINTILLA_LANGUAGES_CPP_
#define _SCINTILLA_LANGUAGES_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "Languages.h"
#include "Original/lexilla/include/SciLexer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Keywords. Those of SQL are what SQLite knows. All in lower case for the languages where upper and lower case are the same.

static const char gCppWords[] =
	"alignas alignof and asm auto bool break case catch char char16_t char32_t char8_t class co_await co_return co_yield concept const "
	"const_cast consteval constexpr constinit continue decltype default delete do double dynamic_cast else enum explicit export extern "
	"false final float for friend goto if inline int long mutable namespace new noexcept not nullptr operator or override private "
	"protected public register reinterpret_cast requires restrict return short signed sizeof static static_assert static_cast struct "
	"switch template this thread_local throw true try typedef typeid typename union unsigned using virtual void volatile wchar_t while "
	"xor";

static const char gCsharpWords[] =
	"abstract add alias and as async await base bool break byte case catch char checked class const continue decimal default delegate "
	"do double dynamic else enum event explicit extern false file finally fixed float for foreach from get global goto group if "
	"implicit in init int interface internal into is join let lock long managed nameof namespace new nint not notnull null object on "
	"operator or orderby out override params partial private protected public readonly record ref remove required return sbyte scoped "
	"sealed select set short sizeof stackalloc static string struct switch this throw true try typeof uint ulong unchecked unmanaged "
	"unsafe ushort using value var virtual void volatile when where while with yield";

static const char gJavaWords[] =
	"abstract assert boolean break byte case catch char class const continue default do double else enum extends false final finally "
	"float for goto if implements import instanceof int interface long native new null package private protected public record return "
	"short static strictfp super switch synchronized this throw throws transient true try var void volatile while yield";

static const char gJavascriptWords[] =
	"abstract any as async await boolean break case catch class const constructor continue debugger declare default delete do else enum "
	"export extends false finally for from function get if implements import in instanceof interface keyof let module namespace never "
	"new null number of package private protected public readonly return set static string super switch symbol this throw true try type "
	"typeof undefined unknown var void while with yield";

static const char gSqlWords[] =
	"abort action add after all alter always analyze and as asc attach autoincrement before begin between by cascade case cast check "
	"collate column commit conflict constraint create cross current current_date current_time current_timestamp database default "
	"deferrable deferred delete desc detach distinct do drop each else end escape except exclude exclusive exists explain fail filter "
	"first following for foreign from full generated glob group groups having if ignore immediate in index indexed initially inner "
	"insert instead intersect into is isnull join key last left like limit match materialized natural no not nothing notnull null nulls "
	"of offset on or order others outer over partition plan pragma preceding primary query raise range recursive references regexp "
	"reindex release rename replace restrict returning right rollback row rows savepoint select set table temp temporary then ties to "
	"transaction trigger unbounded union unique update using vacuum values view virtual when where window with without";

static const char gPythonWords[] =
	"False None True and as assert async await break case class continue def del elif else except finally for from global if import in "
	"is lambda match nonlocal not or pass raise return try while with yield";

static const char gLuaWords[] =
	"and break do else elseif end false for function goto if in local nil not or repeat return then true until while";

static const char gBashWords[] =
	"case cd do done echo elif else esac eval exec exit export false fi for function if in local printf read readonly return select set "
	"shift source test then trap true until unset while";

//Of TightOS and of Windows, with what follows an IF or a FOR.
static const char gBatchWords[] =
	"assoc call cd chdir choice cli cls cmd color copy date defined del delims dir disabledelayedexpansion disableextensions do "
	"driver drivers echo else enabledelayedexpansion enableextensions endlocal eol equ erase errorlevel exist exit fc find findstr "
	"for ftype geq goto gtr help if in kill leq libs lss md memory mkdir mklink more mouse move neq not now nul off on path pause "
	"popd prompt ps pushd rd reboot rem ren rename rmdir robocopy set setlocal shift skip sort start switch taskkill time timeout "
	"title tokens tree type usebackq ver verify vol wait where xcopy";

static const char gRustWords[] =
	"as async await break const continue crate dyn else enum extern false fn for if impl in let loop match mod move mut pub ref return "
	"self Self static struct super trait true type union unsafe use where while";

static const char gAsmWords[] =
	"adc add and bsf bsr bswap bt btc btr bts call cbw cdq cdqe clc cld cli clts cmc cmova cmovae cmovb cmovbe cmovc cmove cmovg cmovge "
	"cmovl cmovle cmovne cmovnz cmovz cmp cmpsb cmpsd cmpsq cmpsw cmpxchg cmpxchg16b cmpxchg8b cpuid cqo cwd cwde dec div fninit "
	"fxrstor fxsave hlt idiv imul in inc insb insd insw int int3 invd invlpg iret iretd iretq ja jae jb jbe jc je jecxz jg jge jl jle "
	"jmp jna jnae jnb jnbe jnc jne jng jnge jnl jnle jno jnp jns jnz jo jp js jz lahf lea leave lfence lgdt lidt lldt lmsw lock lodsb "
	"lodsd lodsq lodsw loop loope loopne ltr mfence mov movabs movaps movd movdqa movdqu movq movsb movsd movsq movsw movsx movsxd "
	"movups movzx mul neg nop not or out outsb outsd outsw pause pop popa popad popf popfd popfq prefetchnta push pusha pushad pushf "
	"pushfd pushfq rcl rcr rdmsr rdrand rdseed rdtsc rdtscp rep repe repne ret retf retfq retn rol ror sahf sal sar sbb scasb scasd "
	"scasq scasw seta setae setb setbe setc sete setg setge setl setle setne setnz setz sfence sgdt shl shld shr shrd sidt sldt smsw "
	"stc std sti stosb stosd stosq stosw str sub swapgs syscall sysenter sysexit sysret sysretq test ud2 wbinvd wrmsr xadd xchg xlatb "
	"xor xorps xrstor xsave xsetbv";

static const char gAsmRegisters[] =
	"ah al ax bh bl bp bpl bx ch cl cr0 cr2 cr3 cr4 cr8 cs cx dh di dil dl dr0 dr1 dr2 dr3 dr6 dr7 ds dx eax ebp ebx ecx edi edx es esi "
	"esp fs gs r10 r10b r10d r10w r11 r11b r11d r11w r12 r12b r12d r12w r13 r13b r13d r13w r14 r14b r14d r14w r15 r15b r15d r15w r8 r8b "
	"r8d r8w r9 r9b r9d r9w rax rbp rbx rcx rdi rdx rip rsi rsp si sil sp spl ss xmm0 xmm1 xmm2 xmm3 xmm4 xmm5 xmm6 xmm7 xmm8 xmm9 "
	"xmm10 xmm11 xmm12 xmm13 xmm14 xmm15";

static const char gAsmDirectives[] =
	"%assign %define %elif %else %endif %endmacro %endrep %error %if %ifdef %ifidn %ifndef %include %macro %rep %undef absolute align "
	"alignb at bits common cpu db dd default do dq dt dw dy endstruc equ extern global iend incbin istruc org resb resd resq rest resw "
	"section segment struc times use16 use32 use64";

static const char gCssWords[] =
	"align-content align-items align-self animation background background-color background-image background-position background-repeat "
	"background-size border border-bottom border-collapse border-color border-left border-radius border-right border-spacing border-style "
	"border-top border-width bottom box-shadow box-sizing clear clip color content cursor direction display filter flex flex-basis "
	"flex-direction flex-flow flex-grow flex-shrink flex-wrap float font font-family font-size font-style font-weight gap grid "
	"grid-area grid-column grid-row grid-template height justify-content left letter-spacing line-height list-style list-style-type "
	"margin margin-bottom margin-left margin-right margin-top max-height max-width min-height min-width opacity order outline overflow "
	"overflow-x overflow-y padding padding-bottom padding-left padding-right padding-top position right table-layout text-align text-decoration "
	"text-indent text-overflow text-shadow text-transform top transform transition vertical-align visibility white-space "
	"width word-break word-spacing word-wrap z-index";

static const char gHtmlWords[] =
	"a abbr action address alt area article aside async audio b base blockquote body border br button canvas caption cellpadding "
	"cellspacing center charset checked cite class code col colgroup cols colspan content data dd defer del details dfn dialog dir "
	"disabled div dl doctype dt em embed enctype fieldset figcaption figure font footer for form frame frameset h1 h2 h3 h4 h5 h6 head "
	"header height hidden hr href html http-equiv i id iframe img input ins kbd label lang legend li link main map mark max maxlength "
	"media meta method min multiple name nav noscript object ol onclick onload optgroup option output p param placeholder pre progress "
	"q readonly rel required role rows rowspan s samp script section select selected small source span src srcset strike strong style "
	"sub summary sup svg tabindex table target tbody td template textarea tfoot th thead time title tr track tt type u ul value var "
	"video wbr width";

//The types of SQLite, SQL Server, MySQL and PostgreSQL, and the functions that most of them have.
static const char gSqlTypes[] =
	"abs avg bigint binary bit blob bool boolean ceiling changes char char_length character charindex clob coalesce concat convert "
	"count cume_dist datalength date dateadd datediff datename datepart datetime datetime2 datetimeoffset day decimal dense_rank "
	"double first_value float floor format getdate getutcdate group_concat hex ifnull iif image instr int integer isdate isnumeric "
	"json json_extract json_value julianday lag last_insert_rowid last_value lead len length lower ltrim max min money month nchar "
	"newid ntext nth_value ntile nullif numeric nvarchar object_id patindex percent_rank power printf quotename random rank real "
	"replicate reverse round row_number rowversion rtrim scope_identity serial sign smalldatetime smallint smallmoney sql_variant "
	"sqrt square strftime string_agg stuff substr substring sum text time timestamp tinyint total trim try_cast try_convert typeof "
	"unicode uniqueidentifier upper uuid varbinary varchar xml year zeroblob";

static const char gGoWords[] =
	"any append bool break byte cap case chan clear close comparable complex128 complex64 const continue copy default defer delete "
	"else error fallthrough false float32 float64 for func go goto if import int int16 int32 int64 int8 interface iota len make map "
	"max min new nil package panic print println range recover return rune select string struct switch true type uint uint16 uint32 "
	"uint64 uint8 uintptr var";

static const char gKotlinWords[] =
	"abstract actual annotation as break by catch class companion const constructor continue crossinline data do dynamic else enum "
	"expect external false final finally for fun get if import in infix init inline inner interface internal is it lateinit noinline "
	"null object open operator out override package private protected public reified return sealed set super suspend tailrec this "
	"throw true try typealias typeof val var vararg when where while";

static const char gSwiftWords[] =
	"Any Self actor as associatedtype async await break case catch class continue convenience default defer deinit didSet do else "
	"enum extension fallthrough false fileprivate final for func get guard if import in indirect infix init inout internal is lazy "
	"let mutating nil nonmutating open operator optional override postfix precedencegroup prefix private protocol public repeat "
	"required rethrows return self set some static struct subscript super switch throw throws true try typealias unowned var weak "
	"where while willSet";

static const char gPhpWords[] =
	"abstract and array as bool break callable case catch class clone const continue declare default die do echo else elseif empty "
	"enddeclare endfor endforeach endif endswitch endwhile enum eval exit extends false final finally float fn for foreach function "
	"global goto if implements include include_once instanceof insteadof int interface isset iterable list match mixed namespace new "
	"null object or parent print private protected public readonly require require_once return self static string switch this throw "
	"trait true try unset use var void while xor yield";

static const char gPerlWords[] =
	"BEGIN END and bless chomp chop chr close cmp continue defined delete die do each else elsif eof eq eval exists exit for foreach "
	"ge getc goto grep gt if index join keys last lc le length local lt map my ne next no not oct open or ord our package pop pos "
	"print printf push quotemeta rand read redo ref require return reverse say scalar seek shift sort splice split sprintf sub substr "
	"tie uc undef unless unlink unshift until use values wantarray warn while write xor";

static const char gRubyWords[] =
	"BEGIN END __FILE__ __LINE__ alias and attr_accessor attr_reader attr_writer begin break case class def defined? do else elsif "
	"end ensure extend false for if in include lambda loop module next nil not or prepend private proc protected public puts raise "
	"redo require require_relative rescue retry return self super then true undef unless until when while yield";

static const char gPowershellWords[] =
	"begin break catch class continue data do dynamicparam else elseif end enum exit filter finally for foreach from function hidden "
	"if in param process return static switch throw trap try until using var while";

static const char gCmakeWords[] =
	"add_compile_definitions add_compile_options add_custom_command add_custom_target add_definitions add_dependencies add_executable "
	"add_library add_link_options add_subdirectory add_test block break cmake_dependent_option cmake_language cmake_minimum_required "
	"cmake_parse_arguments cmake_path cmake_policy configure_file continue else elseif enable_language enable_testing endblock "
	"endforeach endfunction endif endmacro endwhile execute_process export file find_file find_library find_package find_path "
	"find_program foreach function get_cmake_property get_directory_property get_filename_component get_property get_target_property "
	"if include include_directories include_guard install link_directories link_libraries list macro mark_as_advanced math message "
	"option project return separate_arguments set set_directory_properties set_property set_source_files_properties "
	"set_target_properties source_group string target_compile_definitions target_compile_features target_compile_options "
	"target_include_directories target_link_directories target_link_libraries target_link_options target_precompile_headers "
	"target_sources try_compile try_run unset variable_watch while";

static const char gCmakeParameters[] =
	"ALIAS ALL AND APPEND ARGS CACHE COMMAND COMMENT COMPONENT COMPONENTS CONFIG CONFIGURE DEFINED DEPENDS DESTINATION DIRECTORY "
	"EQUAL EXISTS FALSE FATAL_ERROR FILES FORCE GLOB GLOB_RECURSE GREATER GREATER_EQUAL IMPORTED INTERFACE INTERNAL IN_LIST LANGUAGES "
	"LESS LESS_EQUAL MATCHES MODULE NAMES NOT OBJECT OFF ON OR OUTPUT OUTPUT_VARIABLE PARENT_SCOPE PATH PATHS PRIVATE PROGRAMS "
	"PROPERTIES PROPERTY PUBLIC QUIET REQUIRED RESULT_VARIABLE SHARED SOURCES STATIC STATUS STREQUAL STRING TARGET TARGETS TRUE "
	"VERBATIM VERSION VERSION_EQUAL VERSION_GREATER VERSION_GREATER_EQUAL VERSION_LESS WARNING WORKING_DIRECTORY";

static const char gVbWords[] =
	"addhandler addressof alias and andalso as attribute boolean byref byte byval call case catch cbool cbyte cdate cdbl char cint "
	"class clng const continue cstr ctype date decimal declare default delegate dim directcast do double each else elseif end endif "
	"enum erase error event exit explicit false finally for friend function get gettype global gosub goto handles if implements "
	"imports in inherits integer interface is isnot let lib like long loop me mod module mustinherit mustoverride mybase myclass "
	"namespace new next not nothing notinheritable notoverridable object of on operator option optional or orelse overloads "
	"overridable overrides paramarray partial preserve private property protected public raiseevent readonly redim rem removehandler "
	"resume return sbyte select set shadows shared short single static step stop strict string structure sub synclock then throw to "
	"true try trycast type typeof uinteger ulong until ushort using variant wend when while with withevents writeonly xor";

static const char gPascalWords[] =
	"absolute abstract and array as asm assembler begin boolean break byte cardinal case cdecl char class const constructor continue "
	"default destructor dispinterface div do double downto dynamic else end except exit exports external false file finalization "
	"finally for forward function goto if implementation in inherited initialization inline int64 integer interface is label library "
	"longint message mod nil not object of on operator or out overload override packed private procedure program property protected "
	"public published raise read real record reintroduce repeat resourcestring result self set shl shr single stdcall string then "
	"threadvar to true try type unit until uses var virtual while with word write xor";

static const char gFsharpWords[] =
	"abstract and as assert base begin class default delegate do done downcast downto elif else end exception extern false finally "
	"fixed for fun function global if in inherit inline interface internal lazy let match member module mutable namespace new not "
	"null of open or override private public rec return select sig static struct then to true try type upcast use val void when while "
	"with yield";

static const char gDartWords[] =
	"Function List Map Object Set String abstract as assert async await base bool break case catch class const continue covariant "
	"default deferred do double dynamic else enum export extends extension external factory false final finally for function get hide "
	"if implements import in int interface is late library mixin new null num of on operator part required rethrow return sealed set "
	"show static super switch sync this throw true try typedef var void when while with yield";

static const char gZigWords[] =
	"addrspace align allowzero and anyerror anyframe anyopaque anytype asm async await bool break callconv catch comptime const "
	"continue defer else enum errdefer error export extern f16 f32 f64 false fn for i128 i16 i32 i64 i8 if inline isize linksection "
	"noalias noinline noreturn nosuspend null opaque or orelse packed pub resume return struct suspend switch test threadlocal true "
	"try type u128 u16 u32 u64 u8 undefined union unreachable usingnamespace usize var void volatile while";

static const char gRWords[] =
	"FALSE Inf NA NULL NaN TRUE break else for function if in library next repeat require return source while";

static const char gTclWords[] =
	"after append array bgerror break case catch cd clock close concat continue else elseif eof error eval exec exit expr fconfigure "
	"file fileevent flush for foreach format gets glob global if incr info interp join lappend lindex linsert list llength lrange "
	"lreplace lsearch lset lsort namespace open package pid proc puts pwd read regexp regsub rename return scan seek set socket "
	"source split string subst switch tell then time trace unset update uplevel upvar variable vwait while";

static const char gShaderWords[] =
	"Buffer RWBuffer RWStructuredBuffer RWTexture2D SamplerState StructuredBuffer Texture2D Texture3D TextureCube attribute bool "
	"break bvec2 bvec3 bvec4 cbuffer centroid const continue discard do double else false flat float float2 float3 float3x3 float4 "
	"float4x4 for highp if in inout int int2 int3 int4 invariant isampler2D ivec2 ivec3 ivec4 layout lowp mat2 mat3 mat4 matrix "
	"mediump noperspective numthreads out patch precision register return sample sampler sampler1D sampler2D sampler2DShadow "
	"sampler3D samplerCube smooth static struct switch texture2D true uint uint2 uint3 uint4 uniform uvec2 uvec3 uvec4 varying vec2 "
	"vec3 vec4 void volatile while";

static const char gProtoWords[] =
	"bool bytes double enum extend extensions false fixed32 fixed64 float import int32 int64 map max message oneof option optional "
	"package public repeated required reserved returns rpc service sfixed32 sfixed64 sint32 sint64 stream string syntax to true "
	"uint32 uint64 weak";

static const char gResourceWords[] =
	"ACCELERATORS AUTO3STATE AUTOCHECKBOX AUTORADIOBUTTON BEGIN BITMAP BLOCK CAPTION CHARACTERISTICS CHECKBOX CLASS COMBOBOX CONTROL "
	"CTEXT CURSOR DEFPUSHBUTTON DIALOG DIALOGEX DISCARDABLE EDITTEXT END EXSTYLE FILEFLAGS FILEFLAGSMASK FILEOS FILESUBTYPE FILETYPE "
	"FILEVERSION FONT GROUPBOX ICON LANGUAGE LISTBOX LTEXT MANIFEST MENU MENUEX MENUITEM MESSAGETABLE POPUP PRODUCTVERSION PUSHBUTTON "
	"RADIOBUTTON RCDATA RTEXT SCROLLBAR SEPARATOR STRINGTABLE STYLE VALUE VERSION VERSIONINFO";

//The files that tell a linker where everything goes.
static const char gLinkerWords[] =
	"ABSOLUTE ADDR ALIGN ALIGNOF ASSERT AT BLOCK BYTE CONSTRUCTORS COPY CREATE_OBJECT_SYMBOLS DEFINED DSECT ENTRY EXTERN FILL "
	"FORCE_COMMON_ALLOCATION GROUP HIDDEN INCLUDE INFO INPUT INSERT KEEP LENGTH LOADADDR LONG MAX MEMORY MIN NOCROSSREFS NOLOAD "
	"ORIGIN OUTPUT OUTPUT_ARCH OUTPUT_FORMAT OVERLAY PHDRS PROVIDE PROVIDE_HIDDEN QUAD SEARCH_DIR SECTIONS SEGMENT_START SHORT SIZEOF "
	"SIZEOF_HEADERS SORT SORT_BY_ALIGNMENT SORT_BY_INIT_PRIORITY SORT_BY_NAME SQUAD STARTUP SUBALIGN TARGET VERSION";

static const char gDockerWords[] =
	"ADD ARG AS CMD COPY ENTRYPOINT ENV EXPOSE FROM HEALTHCHECK LABEL MAINTAINER ONBUILD RUN SHELL STOPSIGNAL USER VOLUME WORKDIR";

static const char gJsonWords[] =
	"false null true";

static const char gFortranWords[] =
	"allocatable allocate assign associate block call case character class close common complex contains continue cycle data "
	"deallocate default dimension do elemental else elseif elsewhere end enddo endif entry equivalence exit external format "
	"function go if implicit in inout inquire integer intent interface intrinsic logical module namelist none nullify only open "
	"optional out parameter pause pointer print private procedure program public pure read real recursive result return rewind "
	"save select sequence stop subroutine target then to type use where while write";

static const char gAdaWords[] =
	"abort abs abstract accept access aliased all and array at begin body case constant declare delay delta digits do else elsif "
	"end entry exception exit for function generic goto if in interface is limited loop mod new not null of or others out "
	"overriding package pragma private procedure protected raise range record rem renames requeue return reverse select separate "
	"some subtype synchronized tagged task terminate then type until use when while with xor";

static const char gCobolWords[] =
	"accept add call close compute configuration data delete display divide division else end environment evaluate exit fd file "
	"giving go identification if initialize input into move multiply open output perform pic picture procedure program-id read "
	"rewrite search section set sort start stop string subtract then to until value varying when working-storage write";

static const char gDWords[] =
	"abstract alias align asm assert auto body bool break byte case cast catch char class const continue dchar debug default "
	"delegate delete deprecated do double else enum export extern false final finally float for foreach foreach_reverse function "
	"goto if immutable import in inout int interface invariant is lazy long mixin module new nothrow null out override package "
	"pragma private protected public pure real ref return scope shared short static struct super switch synchronized template this "
	"throw true try typeid typeof ubyte uint ulong union unittest ushort version void wchar while with";

static const char gHaskellWords[] =
	"as case class data default deriving do else family forall foreign hiding if import in infix infixl infixr instance let mdo "
	"module newtype of proc qualified rec then type where";

static const char gErlangWords[] =
	"after and andalso band begin bnot bor bsl bsr bxor case catch cond div end fun if let not of or orelse receive rem try when "
	"xor";

static const char gVhdlWords[] =
	"access after alias all architecture array assert attribute begin block body buffer bus case component configuration constant "
	"disconnect downto else elsif end entity exit file for function generate generic group guarded if impure in inertial inout is "
	"label library linkage literal loop map new next null of on open others out package port postponed procedure process pure "
	"range record register reject report return select severity shared signal subtype then to transport type unaffected units "
	"until use variable wait when while with";

static const char gVerilogWords[] =
	"always and assign begin buf case casex casez default defparam disable edge else end endcase endfunction endmodule endtask "
	"event for force forever fork function if initial inout input integer join logic module nand negedge nor not or output "
	"parameter posedge primitive real reg release repeat supply0 supply1 table task time tri wait while wire";

static const char gMatlabWords[] =
	"break case catch classdef continue else elseif end enumeration events for function global if methods otherwise parfor "
	"persistent properties return spmd switch try while";

static const char gNsisWords[] =
	"Abort Call CreateDirectory CreateShortCut Delete DetailPrint Exec ExecWait File Function FunctionEnd Goto IfFileExists Name "
	"OutFile Page Quit ReadRegStr RMDir Section SectionEnd SetOutPath StrCmp StrCpy WriteRegStr WriteUninstaller";

static const char gLispWords[] =
	"and car cdr cond cons defconstant defmacro defparameter defstruct defun defvar do dolist dotimes eq equal eval format funcall "
	"if lambda let list loop mapcar nil not or progn quote setf setq t unless when define begin set!";

static const char gNimWords[] =
	"addr and as asm bind block break case cast concept const continue converter defer discard distinct div do elif else end enum "
	"except export finally for from func if import in include interface is isnot iterator let macro method mixin mod nil not notin "
	"object of or out proc ptr raise ref return shl shr static template try tuple type using var when while xor yield";

static const char gJuliaWords[] =
	"abstract baremodule begin break catch const continue do else elseif end export false finally for function global if import in "
	"let local macro module mutable primitive quote return struct true try type using where while";

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const LANGUAGE gLanguages[] = {
	{ "cpp", "cpp", " .c .cc .cpp .cxx .h .hh .hpp .hxx .inl .ipp .tcc ", { gCppWords, NULL, NULL, NULL, NULL }, NULL },
	{ "csharp", "cpp", " .cs ", { gCsharpWords, NULL, NULL, NULL, NULL }, NULL },
	{ "java", "cpp", " .java ", { gJavaWords, NULL, NULL, NULL, NULL }, NULL },
	{ "javascript", "cpp", " .js .cjs .mjs .ts .mts .jsx .tsx ", { gJavascriptWords, NULL, NULL, NULL, NULL }, NULL },
	{ "json", "json", " .json .jsonc .json5 .geojson .webmanifest ", { gJsonWords, NULL, NULL, NULL, NULL }, NULL },
	{ "sql", "sql", " .sql ", { gSqlWords, gSqlTypes, NULL, NULL, NULL }, NULL },
	{ "markdown", "markdown", " .md .markdown ", { NULL, NULL, NULL, NULL, NULL }, NULL },
	{ "yaml", "yaml", " .yaml .yml .clangd .clang-format .clang-tidy ", { gJsonWords, NULL, NULL, NULL, NULL }, NULL },
	{ "html", "hypertext", " .htm .html ", { gHtmlWords, gJavascriptWords, NULL, NULL, NULL }, NULL },
	{ "xml", "xml", " .xml .svg .csproj .vbproj .fsproj .vcxproj .filters .slnx .props .targets .resx .xaml .config .manifest .nuspec .plist .rss .xsd .xsl .xslt .wsdl ", { NULL, NULL, NULL, NULL, NULL }, NULL },
	{ "css", "css", " .css ", { gCssWords, NULL, NULL, NULL, NULL }, NULL },
	{ "python", "python", " .py .pyi .pyw ", { gPythonWords, NULL, NULL, NULL, NULL }, NULL },
	{ "lua", "lua", " .lua ", { gLuaWords, NULL, NULL, NULL, NULL }, NULL },
	{ "rust", "rust", " .rs ", { gRustWords, NULL, NULL, NULL, NULL }, NULL },
	{ "bash", "bash", " .sh .bash .bashrc .profile ", { gBashWords, NULL, NULL, NULL, NULL }, NULL },
	{ "batch", "batch", " .bat .cmd ", { gBatchWords, NULL, NULL, NULL, NULL }, NULL },
	{ "asm", "asm", " .asm .inc .nasm ", { gAsmWords, NULL, gAsmRegisters, gAsmDirectives } },
	{ "gas", "gas", " .s ", { NULL, NULL, NULL, NULL, NULL }, NULL },
	{ "makefile", "makefile", " .mak .mk ", { NULL, NULL, NULL, NULL, NULL }, NULL },
	{ "diff", "diff", " .diff .patch ", { NULL, NULL, NULL, NULL, NULL }, NULL },
	{ "ini", "props", " .ini .inf .cfg .conf .env .properties .editorconfig .gitconfig .gitmodules .gitignore .gitattributes ", { NULL, NULL, NULL, NULL, NULL }, NULL },
	{ "scss", "css", " .scss ", { gCssWords, NULL, NULL, NULL, NULL }, "lexer.css.scss.language" },
	{ "less", "css", " .less ", { gCssWords, NULL, NULL, NULL, NULL }, "lexer.css.less.language" },
	{ "toml", "toml", " .toml ", { gJsonWords, NULL, NULL, NULL, NULL }, NULL },
	{ "powershell", "powershell", " .ps1 .psm1 .psd1 ", { gPowershellWords, NULL, NULL, NULL, NULL }, NULL },
	{ "cmake", "cmake", " .cmake ", { gCmakeWords, gCmakeParameters, NULL, NULL, NULL }, NULL },
	{ "docker", "bash", " .dockerfile ", { gDockerWords, NULL, NULL, NULL, NULL }, NULL },
	{ "registry", "registry", " .reg ", { NULL, NULL, NULL, NULL, NULL }, NULL },
	{ "resource", "cpp", " .rc .rc2 ", { gResourceWords, NULL, NULL, NULL, NULL }, NULL },
	{ "linker", "cpp", " .ld .lds ", { gLinkerWords, NULL, NULL, NULL, NULL }, NULL },
	{ "go", "cpp", " .go ", { gGoWords, NULL, NULL, NULL, NULL }, NULL },
	{ "kotlin", "cpp", " .kt .kts ", { gKotlinWords, NULL, NULL, NULL, NULL }, NULL },
	{ "swift", "cpp", " .swift ", { gSwiftWords, NULL, NULL, NULL, NULL }, NULL },
	{ "php", "hypertext", " .php .phtml ", { gHtmlWords, gJavascriptWords, NULL, NULL, gPhpWords }, NULL },
	{ "perl", "perl", " .pl .pm ", { gPerlWords, NULL, NULL, NULL, NULL }, NULL },
	{ "ruby", "ruby", " .rb .rake .gemspec ", { gRubyWords, NULL, NULL, NULL, NULL }, NULL },
	{ "vb", "vb", " .vb .bas .vbs .frm .cls ", { gVbWords, NULL, NULL, NULL, NULL }, NULL },
	{ "pascal", "pascal", " .pas .pp .dpr .lpr ", { gPascalWords, NULL, NULL, NULL, NULL }, NULL },
	{ "fsharp", "fsharp", " .fs .fsi .fsx ", { gFsharpWords, NULL, NULL, NULL, NULL }, NULL },
	{ "dart", "dart", " .dart ", { gDartWords, NULL, NULL, NULL, NULL }, NULL },
	{ "zig", "zig", " .zig ", { gZigWords, NULL, NULL, NULL, NULL }, NULL },
	{ "r", "r", " .r ", { gRWords, NULL, NULL, NULL, NULL }, NULL },
	{ "tcl", "tcl", " .tcl ", { gTclWords, NULL, NULL, NULL, NULL }, NULL },
	{ "latex", "latex", " .tex .sty ", { NULL, NULL, NULL, NULL, NULL }, NULL },
	{ "shader", "cpp", " .glsl .vert .frag .geom .comp .hlsl .fx ", { gShaderWords, NULL, NULL, NULL, NULL }, NULL },
	{ "protobuf", "cpp", " .proto ", { gProtoWords, NULL, NULL, NULL, NULL }, NULL },
	{ "fortran", "fortran", " .f90 .f95 .f03 .f08 ", { gFortranWords, NULL, NULL, NULL, NULL }, NULL },
	{ "ada", "ada", " .ada .adb .ads ", { gAdaWords, NULL, NULL, NULL, NULL }, NULL },
	{ "cobol", "COBOL", " .cob .cbl .cpy ", { gCobolWords, NULL, NULL, NULL, NULL }, NULL },
	{ "d", "d", " .d .di ", { gDWords, NULL, NULL, NULL, NULL }, NULL },
	{ "haskell", "haskell", " .hs .lhs ", { gHaskellWords, NULL, NULL, NULL, NULL }, NULL },
	{ "erlang", "erlang", " .erl .hrl ", { gErlangWords, NULL, NULL, NULL, NULL }, NULL },
	{ "vhdl", "vhdl", " .vhd .vhdl ", { gVhdlWords, NULL, NULL, NULL, NULL }, NULL },
	{ "verilog", "verilog", " .v .vh .sv .svh ", { gVerilogWords, NULL, NULL, NULL, NULL }, NULL },
	{ "matlab", "matlab", " .m ", { gMatlabWords, NULL, NULL, NULL, NULL }, NULL },
	{ "nsis", "nsis", " .nsi .nsh ", { gNsisWords, NULL, NULL, NULL, NULL }, NULL },
	{ "lisp", "lisp", " .lisp .lsp .cl .el .scm .ss .clj ", { gLispWords, NULL, NULL, NULL, NULL }, NULL },
	{ "nim", "nim", " .nim .nims ", { gNimWords, NULL, NULL, NULL, NULL }, NULL },
	{ "julia", "julia", " .jl ", { gJuliaWords, NULL, NULL, NULL, NULL }, NULL },
};

//From LexicalStyles.iface of Lexilla, by what the names of the styles say. See README.txt. The identifiers of YAML are what is before a ":".
static const struct {
	int iLexer;
	const char *sKinds;
} gStyles[] = {
	{ SCLEX_PYTHON, ".cnssksski..cskissssi" },
	{ SCLEX_NIMROD, ".cnssksski..cskissssi" },
	{ SCLEX_CPP, ".cccnkss.i..sssckccksssccscs" },
	{ SCLEX_BULLANT, ".cccnkss.i..sssckccksssccscs" },
	{ SCLEX_TACL, ".cccnkss.i..sssckccksssccscs" },
	{ SCLEX_TAL, ".cccnkss.i..sssckccksssccscs" },
	{ SCLEX_COBOL, ".cccnksski......k" },
	{ SCLEX_D, ".ccccnkkkisss..cccsskkk" },
	{ SCLEX_TCL, ".ccnss......kkkkkkkkcc" },
	{ SCLEX_HTML, ".kkiinss.cik........c.kisse.icc.        ..cccnkkssisss...cccnkkssisss...cnks.s....cnks.s....cnssksski...i..cnssksski...sskniccs" },
	{ SCLEX_XML, ".kkiinss.cik........c.kisse.icc.        ..cccnkkssisss...cccnkkssisss...cnks.s....cnks.s....cnssksski...i..cnssksski...sskniccs" },
	{ SCLEX_PERL, ".eccnkss.i..iiiiis.ssksssssssssc        i..s..........si.s...ss.sss" },
	{ SCLEX_RUBY, ".eccnksski..sii.iksksssssssssk..        .ssss" },
	{ SCLEX_VB, ".cnksi..nskkk..iennccck" },
	{ SCLEX_VBSCRIPT, ".cnksi..nskkk..iennccck" },
	{ SCLEX_POWERBASIC, ".cnksi..nskkk..iennccck" },
	{ SCLEX_BLITZBASIC, ".cnksi..nskkk..iennccck" },
	{ SCLEX_PUREBASIC, ".cnksi..nskkk..iennccck" },
	{ SCLEX_FREEBASIC, ".cnksi..nskkk..iennccck" },
	{ SCLEX_PROPERTIES, ".ckiik" },
	{ SCLEX_LATEX, ".kkickics..ke" },
	{ SCLEX_LUA, ".cccnksssi..skkkkkkki" },
	{ SCLEX_ERRORLIST, "....k" },
	{ SCLEX_BATCH, ".cki.ki.i" },
	{ SCLEX_TCMD, ".cki.k....i" },
	{ SCLEX_MAKEFILE, ".ci..k...s" },
	{ SCLEX_DIFF, ".ckk" },
	{ SCLEX_CONF, ".cn..is..k" },
	{ SCLEX_AVE, ".cnk..sns..kkkkkk" },
	{ SCLEX_ADA, ".k.n.ssssice" },
	{ SCLEX_BAAN, ".ccnksi..skkkkkkkk..k..i" },
	{ SCLEX_LISP, ".cnkkis.s...c" },
	{ SCLEX_EIFFEL, ".cnkss..s" },
	{ SCLEX_EIFFELKW, ".cnkss..s" },
	{ SCLEX_NNCRONTAB, ".c.kk..ns" },
	{ SCLEX_FORTH, ".cc..kkkkns" },
	{ SCLEX_MATLAB, ".cknks..s" },
	{ SCLEX_MAXIMA, ".kcnski" },
	{ SCLEX_SCRIPTOL, "..c..cnsssk..ski" },
	{ SCLEX_ASM, ".cns..kk.iicsskcs" },
	{ SCLEX_AS, ".cns..kk.iicsskcs" },
	{ SCLEX_FORTRAN, ".cnsss..kkki.i" },
	{ SCLEX_F77, ".cnsss..kkki.i" },
	{ SCLEX_CSS, ".kkkk....c..kss.i.i.ki.i" },
	{ SCLEX_POV, ".ccn..sskkkkkkkkk" },
	{ SCLEX_LOUT, ".cnkkkks..s" },
	{ SCLEX_ESCRIPT, ".cccnks...kk" },
	{ SCLEX_PS, ".cc.n.ks.i...sse" },
	{ SCLEX_NSIS, ".cssskiiikk.isnk.kc" },
	{ SCLEX_MMIXAL, ".ci......n.ssin.i" },
	{ SCLEX_CLW, ".icsin.skknksi.e" },
	{ SCLEX_LOT, ".k" },
	{ SCLEX_YAML, ".cikni..e" },
	{ SCLEX_TEX, "...ik" },
	{ SCLEX_METAPOST, "...ik" },
	{ SCLEX_ERLANG, ".cinks..ksi.i.ccccssss" },
	{ SCLEX_OCTAVE, ".cknks..s" },
	{ SCLEX_JULIA, ".cnkkks...siiscsksieki" },
	{ SCLEX_MSSQL, ".ccns..i.ki.ik.i" },
	{ SCLEX_VERILOG, ".cccnkskki..s......ic" },
	{ SCLEX_KIX, ".cssniikk.c" },
	{ SCLEX_GUI4CLI, ".cci.i.ks" },
	{ SCLEX_SPECMAN, ".sccnkskki..ss.....i" },
	{ SCLEX_AU3, ".ccnkkis.i.i" },
	{ SCLEX_APDL, ".ccns.k.kkk.k" },
	{ SCLEX_BASH, ".ecnkss..iisss" },
	{ SCLEX_ASN1, ".c.s.iki.i" },
	{ SCLEX_VHDL, ".ccns..sk.i..ikc" },
	{ SCLEX_CAML, "..kkkkn.ns.scccc" },
	{ SCLEX_HASKELL, "..knssk......cccc.iskc" },
	{ SCLEX_TADS3, "..icc.kn.ssski..siii" },
	{ SCLEX_REBOL, ".cc..sssn.....k...nn.kkkkkkkk" },
	{ SCLEX_SQL, ".cccnkis.....c.ckcciiiii" },
	{ SCLEX_SMALLTALK, ".snci.....i..kis" },
	{ SCLEX_FLAGSHIP, ".cccccckkkknsi..ns.k..cckknsi..s" },
	{ SCLEX_CSOUND, ".cn.s..kkciiiiis" },
	{ SCLEX_INNOSETUP, ".ckiki.ckkss" },
	{ SCLEX_OPAL, ".ccnk.s" },
	{ SCLEX_SPICE, "..kkkn..c" },
	{ SCLEX_CMAKE, ".cssskiii...isn" },
	{ SCLEX_GAP, "..kkkkss.cns" },
	{ SCLEX_PLM, ".csn...k" },
	{ SCLEX_PROGRESS, ".nkssi....cccii" },
	{ SCLEX_ABAQUS, ".ccns.k.kkk.k" },
	{ SCLEX_ASYMPTOTE, ".ccnkss..sck" },
	{ SCLEX_R, ".ckkknss...sssss" },
	{ SCLEX_MAGIK, ".cssn.......kk.ic" },
	{ SCLEX_POWERSHELL, ".cssni..kk.kicssc" },
	{ SCLEX_MYSQL, ".cciiinkkiksss.k.siiik" },
	{ SCLEX_PO, ".c..ss...ci.ssse" },
	{ SCLEX_PASCAL, "..ccciinnksss..s" },
	{ SCLEX_SORCUS, ".kicss..n" },
	{ SCLEX_POWERPRO, ".ccnkkkkss...sssk" },
	{ SCLEX_SML, "..kkkkn.ns.scccc" },
	{ SCLEX_MARKDOWN, "..nnnnkkkkkk.nnc.kisss..k" },
	{ SCLEX_TXT2TAGS, "..ssiikkkkkks..ss.isssc.i" },
	{ SCLEX_A68K, ".cnnns.ssikiis.iccc" },
	{ SCLEX_MODULA, ".c.kkknnnssss..k.s" },
	{ SCLEX_COFFEESCRIPT, ".cccnkss.i..sssckccksscsci" },
	{ SCLEX_AVS, ".cccn..ssk..k.i" },
	{ SCLEX_ECL, ".ccnsk.s.i..sssckcckkkkc" },
	{ SCLEX_OSCRIPT, ".cccinss..ik.iikii" },
	{ SCLEX_VISUALPROLOG, ".kkkcccc.i.n....sse.s.s" },
	{ SCLEX_STTXT, ".cckik.nn..ssss.ni" },
	{ SCLEX_KVIRC, ".ccskkkkin.ss" },
	{ SCLEX_RUST, ".ccccnkkkkkkksss..niesssss" },
	{ SCLEX_DMAP, ".cnsss..kkk" },
	{ SCLEX_DMIS, ".csnkkk..i" },
	{ SCLEX_REGISTRY, ".c.snikksksi" },
	{ SCLEX_BIBTEX, "...ki.c" },
	{ SCLEX_SREC, "..ii......i" },
	{ SCLEX_IHEX, "..ii......i" },
	{ SCLEX_TEHEX, "..ii......i" },
	{ SCLEX_JSON, ".nssiscc.i.kke" },
	{ SCLEX_EDIFACT, "" },
	{ SCLEX_STATA, ".cccn..sikii" },
	{ SCLEX_SAS, ".cccn..sikiikkik" },
	{ SCLEX_NIM, ".ccccnssksss.se" },
	{ SCLEX_CIL, ".cckkksi..s" },
	{ SCLEX_X12, "...k.k" },
	{ SCLEX_DATAFLEX, "....ciinnkssk" },
	{ SCLEX_HOLLYWOOD, ".ccnk...ssi...n" },
	{ SCLEX_RAKU, ".ecccsccsssssss.ni.kk.i.....k" },
	{ SCLEX_FSHARP, ".kkkkk..ccin.nsss.i" },
	{ SCLEX_ASCIIDOC, ".ssiikkkkkk..sis.ccssiii" },
	{ SCLEX_GDSCRIPT, ".cnsskssk...cski" },
	{ SCLEX_TOML, ".c.kn.ke.sssssns" },
	{ SCLEX_TROFF, "..kn.sc.ssssssssssssssssssss" },
	{ SCLEX_DART, ".ccccsssssssss.s.siink.kkkks" },
	{ SCLEX_ZIG, ".cccn.ssss.kkkkkkss" },
	{ SCLEX_NIX, ".ccsss..snk.kkkks" },
	{ SCLEX_SINEX, ".c..nn" },
	{ SCLEX_ESCSEQ, "" },
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

const LANGUAGE *Languages::Find(const char *sName)
{
	for(uint uLanguage = 0; sName && uLanguage < sizeof(gLanguages) / sizeof(gLanguages[0]); uLanguage++)
	{
		if(strcmpi(gLanguages[uLanguage].sName, sName) == 0)
		{
			return &gLanguages[uLanguage];
		}
	}
	return NULL;
}

//If the extension, with its length, is one of the list. Upper and lower case are the same.
static bool HasExtension(const char *sList, const char *sExtension, uint uLength)
{
	for(; *sList; sList++)
	{
		if(sList[0] == ' ' && strnicmp(sList + 1, sExtension, uLength) == 0 && sList[1 + uLength] == ' ')
		{
			return true;
		}
	}
	return false;
}

const LANGUAGE *Languages::FindByFile(const char *sFileName)
{
	const char *sExtension = NULL;
	const char *sName = sFileName;
	for(const char *sChar = sFileName; *sChar; sChar++)
	{
		if(*sChar == '\\' || *sChar == '/')
		{
			sName = sChar + 1;
			sExtension = NULL;
		}
		else if(*sChar == '.')
		{
			sExtension = sChar;
		}
	}
	static const struct {
		const char *sName;
		const char *sLanguage;
	} gNames[] = {
		{ "Makefile", "makefile" }, { "GNUmakefile", "makefile" }, { "CMakeLists.txt", "cmake" }, { "Dockerfile", "docker" }, { "Gemfile", "ruby" }, { "Rakefile", "ruby" }
	};
	for(uint uName = 0; uName < sizeof(gNames) / sizeof(gNames[0]); uName++)
	{
		if(strcmpi(sName, gNames[uName].sName) == 0)
		{
			return Find(gNames[uName].sLanguage);
		}
	}
	if(!sExtension)
	{
		return NULL;
	}
	for(uint uLanguage = 0; uLanguage < sizeof(gLanguages) / sizeof(gLanguages[0]); uLanguage++)
	{
		if(HasExtension(gLanguages[uLanguage].sExtensions, sExtension, strlen(sExtension)))
		{
			return &gLanguages[uLanguage];
		}
	}
	return NULL;
}

const char *Languages::Styles(int iLexer)
{
	for(uint uStyles = 0; uStyles < sizeof(gStyles) / sizeof(gStyles[0]); uStyles++)
	{
		if(gStyles[uStyles].iLexer == iLexer)
		{
			return gStyles[uStyles].sKinds;
		}
	}
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
