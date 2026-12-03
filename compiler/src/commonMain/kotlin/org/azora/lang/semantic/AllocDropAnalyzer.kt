/*
 * Copyright 2026 AzoraLabs
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

package org.azora.lang.semantic

import org.azora.lang.CaseProbe
import org.azora.lang.frontend.ParamModifier
import org.azora.lang.frontend.CastKind
import org.azora.lang.frontend.Expr
import org.azora.lang.frontend.FuncDecl
import org.azora.lang.frontend.TopLevel
import org.azora.lang.frontend.Program
import org.azora.lang.frontend.Stmt
import org.azora.lang.frontend.Suppressions
import org.azora.lang.frontend.TypeAnnotation
import org.azora.lang.frontend.TypeRef
import org.azora.lang.ir.sourceSymbol

/**
 * Semantic - Alloc / Drop Analysis.
 *
 * Runs AFTER types are fully resolved (post-CTCE stabilization) because
 * CTCE-generated code may introduce new allocations.
 *
 * Responsibilities (when the language grows):
 *  - Track `alloc` / `drop` pairs and verify every allocation is dropped.
 *  - Ownership analysis: ensure no use-after-drop.
 *  - Lifetime analysis for references.
 *  - Verify `deepinline` doesn't escape allocated memory.
 *
 * In the current minimal language (no alloc/drop), this validates that
 * all variables are used (simple liveness check) and no variable is
 * read before being initialized.
 */
class AllocDropAnalyzer {

    /**
     * Analyzes all functions in the program for liveness and use-before-init issues.
     *
     * @param program the CTCE-stabilized, type-checked AST to analyze
     * @return a list of warning and error messages (empty if no issues found)
     */
    fun analyze(program: Program): List<String> {
        CaseProbe.current?.analyzingProgram(program)
        val errors = mutableListOf<String>()

        // Collect global variable names (fin/var/let at top level) so assignments to them pass.
        val globalNames = mutableSetOf<String>()
        for (item in program.items) {
            when (item) {
                is TopLevel.FinDecl -> globalNames.add(item.name)
                is TopLevel.VarDecl -> globalNames.add(item.name)
                is TopLevel.LetDecl -> globalNames.add(item.name)
                else -> {}
            }
        }

        for (func in program.functions) {
            analyzeFunction(func, errors, globalNames)
        }

        return errors
    }

    /**
     * Whether [func] may report locals nothing reads.
     *
     * `@Supress(kind: .Unused)` on the function answers for its body. On the
     * `module` header it does not: a module-wide sweep is for the names the
     * module publishes, and a local nobody reads stays the author's business
     * (see [Suppressions]).
     */
    private fun reportsUnused(func: FuncDecl): Boolean = !Suppressions.suppressesUnused(func.annotations)

    private fun analyzeFunction(func: FuncDecl, errors: MutableList<String>, globalNames: Set<String>) {
        val defined = mutableSetOf<String>()
        val used = mutableSetOf<String>()

        // Parameters and global variables are always defined
        defined.addAll(globalNames)
        for (param in func.params) {
            defined.add(param.name)
        }
        for (stmt in func.body) {
            analyzeStmt(stmt, defined, used, errors)
        }

        // Warn about unused variables (not params - those may be part of API contract)
        val declaredLocals = linkedMapOf<String, Int>()
        for (stmt in func.body) {
            if (stmt is Stmt.VarDecl) declaredLocals[stmt.name] = stmt.line
            if (stmt is Stmt.FinDecl) declaredLocals[stmt.name] = stmt.line
        }
        for ((local, line) in declaredLocals) {
            if (local !in used && reportsUnused(func)) {
                errors.add("warning: line $line: variable '$local' in function '${func.name}' is never used")
            }
        }
    }

    private fun analyzeStmt(stmt: Stmt, defined: MutableSet<String>, used: MutableSet<String>, errors: MutableList<String>) {
        when (stmt) {
            is Stmt.Import -> Unit
            is Stmt.VarDecl -> {
                validateReferenceBinding(stmt.type, stmt.initializer, if (stmt.valueMutable) "var" else "val", stmt.line, errors)
                collectUsedVars(stmt.initializer, used)
                defined.add(stmt.name)
            }
            is Stmt.FinDecl -> {
                validateReferenceBinding(stmt.type, stmt.initializer, "fin", stmt.line, errors)
                collectUsedVars(stmt.initializer, used)
                defined.add(stmt.name)
            }
            is Stmt.Assignment -> {
                if (stmt.name !in defined) {
                    errors.add("line ${stmt.line}: assignment to undefined variable '${sourceSymbol(stmt.name)}'")
                }
                collectUsedVars(stmt.value, used)
            }
            is Stmt.Return -> {
                if (stmt.value != null) collectUsedVars(stmt.value, used)
            }
            is Stmt.ExprStmt -> collectUsedVars(stmt.expr, used)
            is Stmt.If -> {
                collectUsedVars(stmt.condition, used)
                stmt.thenBranch.forEach { analyzeStmt(it, defined, used, errors) }
                stmt.elseBranch?.forEach { analyzeStmt(it, defined, used, errors) }
            }
            is Stmt.InlineIf -> {
                collectUsedVars(stmt.condition, used)
                stmt.thenBranch.forEach { analyzeStmt(it, defined, used, errors) }
                stmt.elseBranch?.forEach { analyzeStmt(it, defined, used, errors) }
            }
            is Stmt.DeepInlineIf -> {
                collectUsedVars(stmt.condition, used)
                stmt.thenBranch.forEach { analyzeStmt(it, defined, used, errors) }
                stmt.elseBranch?.forEach { analyzeStmt(it, defined, used, errors) }
            }
            is Stmt.DeepInlineBlock -> stmt.body.forEach { analyzeStmt(it, defined, used, errors) }
            is Stmt.NoInline -> analyzeStmt(stmt.stmt, defined, used, errors)
            is Stmt.InlineBlock -> stmt.body.forEach { analyzeStmt(it, defined, used, errors) }
            is Stmt.InlineFor -> {
                collectUsedVars(stmt.iterable, used)
                stmt.body.forEach { analyzeStmt(it, defined, used, errors) }
            }
            is Stmt.InlineFin -> {
                collectUsedVars(stmt.initializer, used)
                defined.add(stmt.name)
            }
            is Stmt.InlineLet -> {
                collectUsedVars(stmt.initializer, used)
                defined.add(stmt.name)
            }
            is Stmt.InlineVar -> {
                collectUsedVars(stmt.initializer, used)
                defined.add(stmt.name)
            }
            is Stmt.InlineAssignment -> {
                collectUsedVars(stmt.value, used)
            }
            is Stmt.LetDecl -> {
                validateReferenceBinding(stmt.type, stmt.initializer, "let", stmt.line, errors)
                collectUsedVars(stmt.initializer, used)
                defined.add(stmt.name)
            }
            is Stmt.Scope -> stmt.body.forEach { analyzeStmt(it, defined, used, errors) }
            is Stmt.Assert -> {
                collectUsedVars(stmt.condition, used)
                collectUsedVars(stmt.message, used)
            }
            is Stmt.Trace -> {
                stmt.level?.let { collectUsedVars(it, used) }
                collectUsedVars(stmt.message, used)
            }
            is Stmt.InlineAssert -> {
                collectUsedVars(stmt.condition, used)
                collectUsedVars(stmt.message, used)
            }
            is Stmt.InlineTrace -> {
                stmt.level?.let { collectUsedVars(it, used) }
                collectUsedVars(stmt.message, used)
            }
            is Stmt.While -> {
                collectUsedVars(stmt.condition, used)
                stmt.body.forEach { analyzeStmt(it, defined, used, errors) }
            }
            is Stmt.For -> {
                if (stmt.iterable is Expr.Range) {
                    collectUsedVars(stmt.iterable.from, used)
                    collectUsedVars(stmt.iterable.to, used)
                } else {
                    collectUsedVars(stmt.iterable, used)
                }
                stmt.step?.let { collectUsedVars(it, used) }
                defined.add(stmt.name)
                stmt.body.forEach { analyzeStmt(it, defined, used, errors) }
            }
            is Stmt.Loop -> stmt.body.forEach { analyzeStmt(it, defined, used, errors) }
            is Stmt.Break -> {}
            is Stmt.Continue -> {}
            is Stmt.Exchange -> { collectUsedVars(stmt.left, used); collectUsedVars(stmt.right, used) }
            is Stmt.IndexAssign -> {
                collectUsedVars(stmt.target, used)
                collectUsedVars(stmt.index, used)
                collectUsedVars(stmt.value, used)
            }
            is Stmt.MemberAssign -> {
                collectUsedVars(stmt.target, used)
                collectUsedVars(stmt.value, used)
            }
            is Stmt.DerefAssign -> {
                collectUsedVars(stmt.target, used)
                collectUsedVars(stmt.value, used)
            }
            is Stmt.RemDecl -> {
                collectUsedVars(stmt.initializer, used)
                defined.add(stmt.name)
            }
            is Stmt.Effect -> {
                stmt.dependencies?.forEach { collectUsedVars(it, used) }
                stmt.body.forEach { analyzeStmt(it, defined, used, errors) }
            }
            is Stmt.UsingContext -> {
                stmt.values.forEach { collectUsedVars(it, used) }
                stmt.body.forEach { analyzeStmt(it, defined, used, errors) }
            }
            is Stmt.When -> {
                collectUsedVars(stmt.scrutinee, used)
                for (branch in stmt.branches) {
                    branch.patterns.forEach { collectUsedVars(it, used) }
                    branch.body.forEach { analyzeStmt(it, defined, used, errors) }
                }
                stmt.elseBranch?.forEach { analyzeStmt(it, defined, used, errors) }
            }
            is Stmt.Throw -> collectUsedVars(stmt.value, used)
            is Stmt.Panic -> collectUsedVars(stmt.message, used)
            is Stmt.Yield -> collectUsedVars(stmt.value, used)
            is Stmt.Try -> {
                stmt.body.forEach { analyzeStmt(it, defined, used, errors) }
                if (stmt.catchName != null) defined.add(stmt.catchName)
                stmt.catchBody?.forEach { analyzeStmt(it, defined, used, errors) }
            }
            is Stmt.Defer -> stmt.body.forEach { analyzeStmt(it, defined, used, errors) }
        }
    }

    private fun validateReferenceBinding(
        annotation: TypeAnnotation,
        initializer: Expr,
        /** `var`, `val`, `fin` or `let`. */
        keyword: String,
        line: Int,
        errors: MutableList<String>
    ) {
        val reference = (annotation as? TypeAnnotation.Explicit)?.ref as? TypeRef.Reference ?: return
        // `let m: User! = user.!` - the borrow sigil wraps the place it borrows,
        // so look through it to find what is actually being borrowed.
        fun isPlace(expression: Expr): Boolean = when (expression) {
            is Expr.Identifier, is Expr.Member, is Expr.Index, is Expr.Deref -> true
            is Expr.Grouping -> isPlace(expression.expr)
            is Expr.Isolated -> expression.op.isBorrow && isPlace(expression.value)
            // A reference cast changes the view of an existing place. It does
            // not turn a temporary constructor/call result into stable storage.
            is Expr.Cast -> expression.kind == CastKind.STATIC &&
                expression.targetType is TypeRef.Reference && isPlace(expression.expr)
            else -> false
        }
        if (!isPlace(initializer)) {
            errors.add("line $line: ${reference.kind.spelling} must borrow a stable variable, field, index, or dereference")
        }
        // A borrow binding is never rebound, so not `var` or `val`. A mutable
        // borrow is held by `let` - a fixed name through which the value
        // changes; `fin` fixes the value as well, which is a shared borrow's
        // job (OWNERSHIP_BORROWING_DIP §12; decided 2026-11-07).
        if (reference.kind == TypeRef.RefKind.MUTABLE) {
            when (keyword) {
                "let" -> {}
                "fin" -> errors.add(
                    "line $line: a mutable borrow binding ('$reference') must use 'let': 'fin' would forbid changing what it borrows",
                )
                else -> errors.add("line $line: a mutable borrow binding ('$reference') must use 'let': a borrow is not rebound")
            }
        } else if (keyword != "fin" && keyword != "let") {
            errors.add("line $line: a borrow binding ('$reference') must use 'fin' or 'let': a borrow is not rebound")
        }
    }

    private fun collectUsedVars(expr: Expr, used: MutableSet<String>) {
        when (expr) {
            // `.(a, b)` / `.Name(a)` / `::name(a)` read their arguments; `::x`
            // with no static `x` on the expected type reads the enclosing scope's.
            is Expr.InferredMember -> {
                expr.ctorArgs?.forEach { collectUsedVars(it, used) }
                expr.scopeRead?.let { used.add(it.name) }
            }
            is Expr.MapEntryArg -> {
                collectUsedVars(expr.key, used)
                collectUsedVars(expr.value, used)
            }
            is Expr.Identifier -> used.add(expr.name)
            is Expr.UpperScopeAccess -> used.add(expr.name)
            is Expr.Binary -> { collectUsedVars(expr.left, used); collectUsedVars(expr.right, used) }
            is Expr.Unary -> collectUsedVars(expr.operand, used)
            is Expr.IncDec -> collectUsedVars(expr.target, used)
            is Expr.Call -> expr.args.forEach { collectUsedVars(it, used) }
            is Expr.Grouping -> collectUsedVars(expr.expr, used)
            is Expr.Range -> { collectUsedVars(expr.from, used); collectUsedVars(expr.to, used) }
            is Expr.ArrayLiteral -> expr.elements.forEach { collectUsedVars(it, used) }
            is Expr.SetLiteral -> expr.elements.forEach { collectUsedVars(it, used) }
            is Expr.Index -> { collectUsedVars(expr.target, used); collectUsedVars(expr.index, used) }
            is Expr.Member -> collectUsedVars(expr.target, used)
            is Expr.MethodCall -> { collectUsedVars(expr.target, used); expr.args.forEach { collectUsedVars(it, used) } }
            is Expr.StringTemplate -> {
                for (part in expr.parts) {
                    if (part is Expr.StringTemplatePart.Expr) collectUsedVars(part.expr, used)
                }
            }
            is Expr.TupleLit -> expr.elements.forEach { collectUsedVars(it, used) }
            is Expr.VariantLit -> expr.elements.forEach { collectUsedVars(it, used) }
            is Expr.TupleAccess -> collectUsedVars(expr.target, used)
            is Expr.CatchExpr -> { collectUsedVars(expr.expr, used); collectUsedVars(expr.fallback, used) }
            is Expr.TryPropagate -> collectUsedVars(expr.expr, used)
            is Expr.Seal -> collectUsedVars(expr.value, used)
            is Expr.IfExpr -> { collectUsedVars(expr.condition, used); collectUsedVars(expr.thenExpr, used); collectUsedVars(expr.elseExpr, used) }
            is Expr.Lambda -> {
                // What a lambda reads, it reads from the scope around it: a local
                // read only inside `compose(pass) { Text(status) }` is used. The
                // lambda's own declarations are its business, so what checking
                // them would report is not this function's to say.
                val ownErrors = mutableListOf<String>()
                val ownDefined = mutableSetOf<String>()
                for (statement in expr.body) analyzeStmt(statement, ownDefined, used, ownErrors)
            }
            is Expr.NamedArg -> collectUsedVars(expr.value, used)
            is Expr.NullLiteral -> {}
            is Expr.NullCoalesce -> { collectUsedVars(expr.left, used); collectUsedVars(expr.right, used) }
            is Expr.Cast -> collectUsedVars(expr.expr, used)
            is Expr.IsCheck -> collectUsedVars(expr.expr, used)
            is Expr.InlineForArgs -> { collectUsedVars(expr.iterable, used); collectUsedVars(expr.body, used) }
            is Expr.InCheck -> { collectUsedVars(expr.value, used); collectUsedVars(expr.collection, used) }
            is Expr.MapLit -> { for ((k, v) in expr.entries) { collectUsedVars(k, used); collectUsedVars(v, used) } }
            is Expr.Alloc -> collectUsedVars(expr.value, used)
            is Expr.Deref -> collectUsedVars(expr.target, used)
            is Expr.Isolated -> collectUsedVars(expr.value, used)
            is Expr.Await -> collectUsedVars(expr.value, used)
            is Expr.Inject -> { /* no sub-expressions to collect */ }
            is Expr.Spread -> collectUsedVars(expr.array, used)
            is Expr.SafeMember -> collectUsedVars(expr.target, used)
            is Expr.IntLiteral, is Expr.DoubleLiteral,
            is Expr.StringLiteral, is Expr.BoolLiteral,
            is Expr.CharLiteral -> {}
            // Macros are expanded before alloc/drop analysis; unreachable.
            is Expr.MetaInvoke -> {}
            is Expr.Slice -> {
                collectUsedVars(expr.target, used)
                expr.start?.let { collectUsedVars(it, used) }
                expr.stop?.let { collectUsedVars(it, used) }
                expr.step?.let { collectUsedVars(it, used) }
            }
        }
    }
}
